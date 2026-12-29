#include "CmdStackTest.h"

#include "Stimpi/Cmd/CommandStack.h"
#include "SceneTest/SceneTestUtils.h"

#include <glm/gtc/type_ptr.hpp>

using namespace Stimpi;

namespace StimpiTest
{

	void CmdStackTest::SetUp()
	{

	}

	void CmdStackTest::TearDown()
	{

	}

	TEST_F(CmdStackTest, PopulateCmdStack)
	{
		Entity entity = EntityFactory::CreateEntity({ ComponentType::QUAD });
		glm::vec3 val{0.0f, 0.0f, 0.0f};

		for (int i = 0; i < 50; i++)
		{
			EntityValueVariant vvalue = glm::vec3{ i, 0.0f, 0.0f };
			Command* cmd = EntityCommand::Create(entity, vvalue, glm::value_ptr(val));
			CommandStack::Push(cmd);
		}

		EXPECT_EQ(CommandStack::Count(), 50);
		EXPECT_EQ(CommandStack::Index(), 0);

		for (int i = 0; i < 50; i++)
		{
			EntityCommand* cmd = reinterpret_cast<EntityCommand*>(CommandStack::LastCmd());
			ASSERT_NE(cmd, nullptr);
			EXPECT_EQ(std::get<glm::vec3>(cmd->GetValue()).x, 49 - i);
		}

		EXPECT_EQ(CommandStack::Count(), 0);
		EXPECT_EQ(CommandStack::Index(), 0);
		EXPECT_EQ(CommandStack::LastCmd(), nullptr);    // nothing left to undo
	}
}