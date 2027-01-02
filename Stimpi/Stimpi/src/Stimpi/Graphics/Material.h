#pragma once

#include "Stimpi/Graphics/Shader.h"

namespace Stimpi
{
	using UniformValuesMap = std::unordered_map<std::string, shader_variant>;

	class ST_API Material
	{
	public:
		Material(AssetHandle shaderHandle);

		// False if the shader is missing, the default one has to be used then
		bool IsValid() const { return m_Valid; }
		std::shared_ptr<Shader> GetShader();
		AssetHandle GetShaderHandle() { return m_ShaderHandle; }
		UniformValuesMap& GetUniformValues() { return m_UnifromValues; }

	private:
		AssetHandle m_ShaderHandle;
		bool m_Valid = false;

		// Uniform data specific to the material
		UniformValuesMap m_UnifromValues;
	};
}