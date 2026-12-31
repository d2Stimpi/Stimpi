#pragma once

#include "Stimpi/Scripting/ScriptRuntime.h"

#include <gtest/gtest.h>

using namespace Stimpi;

namespace StimpiTest
{
	class ScriptInternalCallsTest : public testing::Test
	{
	public:
		void SetUp() override;
		void TearDown() override;
	};
}