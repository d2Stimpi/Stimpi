#include "stpch.h"
#include "Stimpi/Export/ScriptStrings.h"

namespace Stimpi
{
	// The file format is described in ECMA-335, II.24.2
	static uint32_t ReadNumber(const std::string& data, size_t offset, size_t size)
	{
		if (offset > data.size() || size > data.size() - offset)
			throw std::out_of_range("Unexpected end of the assembly");

		uint32_t result = 0;
		for (size_t i = 0; i < size; i++)
			result |= (uint32_t)(uint8_t)data[offset + i] << (8 * i);
		return result;
	}

	// The #US heap: each string has its size in front, in 1, 2 or 4 bytes, and one more byte at the end
	static std::vector<std::u16string> ReadStringHeap(const std::string& data, size_t offset, size_t size)
	{
		std::vector<std::u16string> strings;
		size_t end = offset + size;
		while (offset < end)
		{
			uint32_t length = ReadNumber(data, offset, 1);
			if (length < 0x80)
			{
				offset += 1;
			}
			else if (length < 0xC0)
			{
				length = (length & 0x3F) << 8 | ReadNumber(data, offset + 1, 1);
				offset += 2;
			}
			else
			{
				length = (length & 0x1F) << 24 | ReadNumber(data, offset + 1, 1) << 16 | ReadNumber(data, offset + 2, 1) << 8 | ReadNumber(data, offset + 3, 1);
				offset += 4;
			}

			std::u16string text;
			for (uint32_t i = 0; i + 1 < length; i += 2)
				text.push_back((char16_t)ReadNumber(data, offset + i, 2));
			if (!text.empty())
				strings.push_back(text);

			offset += length;
		}
		return strings;
	}

	static std::vector<std::u16string> ReadMetadata(const std::string& data, size_t root)
	{
		size_t offset = root + 16 + ReadNumber(data, root + 12, 4);	// after the version text
		uint32_t streamCount = ReadNumber(data, offset + 2, 2);
		offset += 4;

		bool hasTables = false;
		for (uint32_t i = 0; i < streamCount; i++)
		{
			uint32_t streamOffset = ReadNumber(data, offset, 4);
			uint32_t streamSize = ReadNumber(data, offset + 4, 4);
			offset += 8;

			std::string name;
			while (char c = (char)ReadNumber(data, offset + name.size(), 1))
				name.push_back(c);
			offset += (name.size() / 4 + 1) * 4;

			if (name == "#US")
				return ReadStringHeap(data, root + streamOffset, streamSize);
			hasTables = hasTables || name == "#~";
		}

		// Every assembly has tables, but not every one has string literals
		if (!hasTables)
			throw std::runtime_error("Not the metadata of an assembly");
		return {};
	}

	std::optional<std::vector<std::u16string>> ReadScriptStrings(const std::filesystem::path& assemblyPath)
	{
		std::ifstream file(assemblyPath, std::ios::binary);
		if (!file)
			return std::nullopt;
		std::string data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

		// The signature of the metadata. The same bytes could also be somewhere else in the file
		for (size_t root = data.find("BSJB"); root != std::string::npos; root = data.find("BSJB", root + 1))
		{
			try
			{
				return ReadMetadata(data, root);
			}
			catch (const std::exception&)
			{
			}
		}
		return std::nullopt;
	}
}
