#include "stpch.h"
#include "Gui/MainManuBar.h"

#include "EditorSettings.h"

#include "Stimpi/Log.h"

#include "Stimpi/Core/ProjectManager.h"
#include "Stimpi/Graphics/Renderer2D.h"

#include "Stimpi/Asset/AssetManager.h"
#include "Stimpi/Asset/ShaderImporter.h"

#include "Stimpi/Scene/SceneManager.h"
#include "Stimpi/Scene/SceneSerializer.h"

#include "Stimpi/Scripting/ScriptDomain.h"
#include "Stimpi/Scripting/ScriptInstance.h"
#include "Stimpi/Scripting/ScriptRuntime.h"
#include "Stimpi/Scripting/ScriptScope.h"

#include "Stimpi/Utils/PlatformUtils.h"
#include "Stimpi/Utils/FileWatcher.h"
#include "Stimpi/Utils/SystemUtils.h"

#include "Gui/Config/GraphicsConfigPanel.h"
#include "Gui/Config/LayersConfigPanel.h"
#include "Gui/Config/PhysicsConfigPanel.h"

#include "Gui/Panels/ExportWindow.h"
#include "Gui/Panels/PrefabInspectWindow.h"

#include "ImGui/src/imgui.h"
#include "ImGui/src/imgui_internal.h"

// Window show toggle includes
#include "Gui/NNode/NGraphPanel.h"
#include "Gui/NNode/NGraphRegistry.h"

#include <SDL.h>

namespace Stimpi
{
	static bool s_ShowDemo = false;
	// Shown in a popup until the user closes it
	static std::string s_Message;

	static void MessagePopup()
	{
		constexpr const char* name = "Stimpi##MessagePopup";

		if (!s_Message.empty() && !ImGui::IsPopupOpen(name))
			ImGui::OpenPopup(name);

		if (ImGui::BeginPopupModal(name, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::TextUnformatted(s_Message.c_str());
			if (ImGui::Button("OK"))
			{
				s_Message.clear();
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
	}

	// TODO: switch to the project instead. The scene, the scripts and the registries of the old one would stay in use for now
	static void OpenProjectAfterRestart(const std::filesystem::path& projectFilePath)
	{
		if (!Project::Load(projectFilePath))
			s_Message = "This project can't be opened, see the log.";
		else if (!EditorSettings::SetLastProject(projectFilePath))
			s_Message = "Failed to save editor.ini, see the log.";
		else
			s_Message = "The project will be opened the next time the Editor is started.\nSave your changes and restart it.";
	}

	static void LoadScene(const std::string& filePath)
	{
		if (!SceneManager::Instance()->LoadScene(filePath))
			s_Message = "This scene can't be opened, see the log.";
	}

	MainMenuBar::MainMenuBar()
	{

	}

	MainMenuBar::~MainMenuBar()
	{

	}

	void MainMenuBar::OnImGuiRender()
	{
		MessagePopup();

		if (ImGui::BeginMainMenuBar())
		{
#pragma region FILE
			if (ImGui::BeginMenu("File"))
			{
				if (ImGui::BeginMenu("New        ##File"))
				{
					if (ImGui::MenuItem("Scene...##FileNew"))
					{
						//SceneManager::Instance()->NewScene();
						std::string filePath = FileDialogs::SaveFile("d2S Scene (*.d2s)\0*.d2s\0");
						if (!filePath.empty())
						{
							AssetMetadata sceneMetadata = { AssetType::SCENE, filePath };
							auto assetManager = ProjectManager::GetActiveProject()->GetEditorAssetManager();
							AssetHandle sceneAssetHandle = assetManager->CreateAsset(sceneMetadata);
							if (sceneAssetHandle)	// Invalid if the file is not in the assets folder
							{
								auto scene = AssetManager::GetAsset<Scene>(sceneAssetHandle);

								// Save a new empty scene to make an actual asset file
								FilePath assetFilePath = filePath;
								if (!SceneManager::Instance()->SaveScene(scene.get(), assetFilePath))
									s_Message = "Failed to save the scene, see the log.";

								// Register scene
								LoadScene(assetFilePath);
							}
							else
							{
								s_Message = "The scene was not created. It has to be in the assets folder of the project.";
							}
						}
					}

					if (ImGui::MenuItem("Project...##FileNew"))
					{
						
					}

					ImGui::EndMenu();
				}

				if (ImGui::BeginMenu("Open##File"))
				{
					if (ImGui::MenuItem("Scene...##FileOpen", "Ctrl+O"))
					{
						std::string filePath = FileDialogs::OpenFile("d2S Scene (*.d2s)\0*.d2s\0");
						if (!filePath.empty())
						{
							LoadScene(filePath);
						}
					}

					if (ImGui::MenuItem("Project...##FileOpen"))
					{
						std::string filePath = FileDialogs::OpenFile("Stimpi Project (*.d2sproj)\0*.d2sproj\0");
						if (!filePath.empty())
							OpenProjectAfterRestart(filePath);
					}

					ImGui::EndMenu();
				}

				// While the scene is played it isn't the one that was edited, and its file would be overwritten with it
				bool isStopped = SceneManager::Instance()->GetActiveScene()->GetRuntimeState() == RuntimeState::STOPPED;
				if (ImGui::BeginMenu("Save##File"))
				{
					if (ImGui::MenuItem("Scene...##FileSave", "Ctrl+Shift+S", false, isStopped))
					{
						std::string filePath = FileDialogs::SaveFile("d2S Scene (*.d2s)\0*.d2s\0");
						if (!filePath.empty())
						{
							if (!SceneManager::Instance()->SaveScene(filePath))
								s_Message = "Failed to save the scene, see the log.";
						}
					}

					if (ImGui::MenuItem("Project##FileSave"))
					{
						if (!ProjectManager::GetActiveProject()->Save())
							s_Message = "Failed to save the project, see the log.";
						// Save NodeGraph registry in assets folder
						auto registryPath = ProjectManager::GetActiveProject()->GetGraphsRegistryPath();
						NGraphRegistry::SerializeGraphRegistry(registryPath);
					}

					ImGui::EndMenu();
				}

				if (ImGui::MenuItem("Quick Save", nullptr, false, isStopped))
				{
					FilePath savePath = SceneManager::Instance()->GetActiveScenePath();
					if (savePath.string().empty())	// The scene is not from a file
						savePath = FileDialogs::SaveFile("d2S Scene (*.d2s)\0*.d2s\0");
					if (!savePath.string().empty())
						if (!SceneManager::Instance()->SaveScene(savePath))
							s_Message = "Failed to save the scene, see the log.";
				}

				ImGui::Separator();
				if (ImGui::MenuItem("Quit"))
				{
					// TODO: Event queue
					ST_CORE_INFO("Quit triggered from Menu!");
					static SDL_Event event;
					event.window.type = SDL_WINDOWEVENT;
					event.window.event = SDL_WINDOWEVENT_CLOSE;
					event.window.windowID = 1;
					SDL_PushEvent(&event);
				}

				ImGui::EndMenu();
			}
#pragma endregion FILE

#pragma region EDIT
			if (ImGui::BeginMenu("Edit"))
			{
				if (ImGui::BeginMenu("Project##Edit"))
				{
					if (ImGui::MenuItem("Graphics"))
					{
						GraphicsConfigPanel::ShowWindow(!GraphicsConfigPanel::IsVisible());
					}

					if (ImGui::MenuItem("Layers"))
					{
						LayersConfigPanel::ShowWindow(!LayersConfigPanel::IsVisible());
					}

					if (ImGui::MenuItem("Physics"))
					{
						PhysicsConfigPanel::ShowWindow(!PhysicsConfigPanel::IsVisible());
					}

					ImGui::EndMenu();
				}

				ImGui::EndMenu();
			}
#pragma endregion EDIT

#pragma region PROJECT
			if (ImGui::BeginMenu("Project"))
			{
				if (ImGui::MenuItem("Export##ProjectExport"))
				{
					ExportWindow::ShowWindow(true);
				}

				ImGui::Separator();
				// TODO: Make it a menu and move project specific configuration items here
				if (ImGui::MenuItem("Configure##ProjectConfigure"))
				{

				}

				ImGui::EndMenu();
			}

#pragma endregion PROJECT

#pragma region WINDOW
			if (ImGui::BeginMenu("Window"))
			{
				// TODO: remove old node graph files
				if (ImGui::MenuItem("Node Panel", nullptr, NGraphPanel::IsVisible()))
				{
					NGraphPanel::ShowWindow(!NGraphPanel::IsVisible());
				}

				if (ImGui::MenuItem("Prefab inspector", nullptr, PrefabInspectWindow::IsVisible()))
				{
					PrefabInspectWindow::ShowWindow(!PrefabInspectWindow::IsVisible());
				}

				ImGui::EndMenu();
			}
#pragma endregion WINDOW

#pragma region TESTING
			if (ImGui::BeginMenu("Testing"))
			{
				if (ImGui::MenuItem("Import Shader"))
				{
					auto shader = ShaderImporter::LoadShader(EnginePaths::Get().m_ShadersDir / "circle.shader");
				}

				if (ImGui::MenuItem("Run system cmd"))
				{
					System::ExecuteCmd("mono\\bin\\mcs TempGenClass.cs -r:D:\\GitHub\\Stimpi\\resources\\scripts\\Stimpi-ScriptCore.dll  -target:library  -out:pera2.dll");
				}

				if (ImGui::MenuItem("Test Custom Script"))
				{
					auto toolDomain = ScriptRuntime::Get().GetToolDomain();
					ScriptScope scope(toolDomain.get());
					auto scriptClass = toolDomain->FindClass("Stimpi", "ClassCompiler");
					if (scriptClass)
					{
						auto scriptInstance = ScriptInstance(scriptClass);
						scriptInstance.InvokeMethod("TestBuild");
					}
					else
					{
						ST_INFO("Class not found!");
					}
				}

				if (ImGui::MenuItem("Field Attributes Test"))
				{
					auto scene = SceneManager::Instance()->GetActiveScene();
					/*std::shared_ptr<ScriptInstance> scriptInstance = ScriptEngine::GetScriptInstance(scene->FindentityByName("Nero"));
					auto& fields = scriptInstance->GetFields();
					for (auto& f : fields)
					{
						auto& field = f.second;
						ST_CORE_INFO("Field {}, serializable: {}", field->GetName(), field->IsSerializable());
					}*/

					auto toolDomain = ScriptRuntime::Get().GetToolDomain();
					ScriptScope scope(toolDomain.get());
					auto scriptClass = toolDomain->FindClass("Stimpi", "AttributeLookup");
					if (scriptClass)
					{
						auto scriptInstance = ScriptInstance(scriptClass);
						auto type = toolDomain->FindReflectionType("Demo.DemoPlayer");
						if (type)
						{
							void* params[2];
							uint32_t value;
							params[0] = type;
							params[1] = &value;
							bool hasOrder = false;
							if (scriptInstance.InvokeMethod("Test_GetScriptOrderAttributeValue", 2, params, hasOrder))
								ST_INFO("DemoPlayer {} ScriptOrder defined with value {}", hasOrder ? "has" : "doesn't have", value);
						}
					}
					else
					{
						ST_INFO("Class not found!");
					}


					/*ScriptEngine::LoadCustomClassesFromCoreAssembly({
						{ "Stimpi", "AttributeLookup" }
					});
					auto scriptClass = ScriptEngine::GetClassByClassIdentifier({ "Stimpi", "AttributeLookup" });
					if (scriptClass)
					{
						auto scriptInstance = ScriptInstance(scriptClass);
						auto type = ScriptEngine::GetMonoReflectionTypeByName("Sandbox.Player");
						if (type)
						{
							void* attrParam[2];
							attrParam[0] = type;
							attrParam[1] = ScriptEngine::CreateMonoString("camera");
							void* res = scriptInstance.InvokeMethod("HasSerializeFieldAttribute", 2, attrParam);
							if (res)
								ST_INFO("camera {} serializable", *(bool*)res ? "is" : "is not");


							attrParam[1] = ScriptEngine::CreateMonoString("m_AnimComponent123");
							res = scriptInstance.InvokeMethod("HasSerializeFieldAttribute", 2, attrParam);
							if (res)
								ST_INFO("m_AnimComponent {} serializable", *(bool*)res ? "is" : "is not");
						}
						else
						{
							ST_INFO("Type not found!");
						}
					}
					else
					{
						ST_INFO("Class not found!");
					}*/
				}

				ImGui::EndMenu();
			}
#pragma endregion TESTING

			if (ImGui::BeginMenu("ImGui"))
			{
				if (ImGui::MenuItem("ShowDemo", nullptr, s_ShowDemo))
				{
					s_ShowDemo = !s_ShowDemo;
				}

				ImGui::EndMenu();
			}

#if 0
			if (ImGui::BeginMenu("Mono"))
			{
				if (ImGui::MenuItem("Reload"))
				{
					ScriptRuntime::Get().ReloadAssembly();
				}

				ImGui::EndMenu();
			}

			// Temp Test stuff
			if (ImGui::BeginMenu("Test"))
			{
				if (ImGui::MenuItem("Folder Watcher"))
				{
					std::filesystem::path assetsPath = ProjectManager::GetActiveProject()->GetProjectDir();
					FileWatcher::AddWatcher(std::filesystem::absolute(assetsPath), FileWatchListener([](SystemShellEvent* e) {
							ST_CORE_INFO("Watcher - received event: [{}] {} - {}", (int)e->GetEventType(), e->GetFilePath(), e->GetNewFilePath());
						}));
				}

				if (ImGui::MenuItem("File Watcher"))
				{
					std::filesystem::path assetsPath = ProjectManager::GetActiveProject()->GetProjectDir();
					std::string filePathStr = std::filesystem::absolute(assetsPath).string() + "\\file.txt";
					std::filesystem::path filePath = filePathStr;
					FileWatcher::AddWatcher(std::filesystem::absolute(filePath), FileWatchListener([](SystemShellEvent* e) {
							ST_CORE_INFO("Watcher - received event: [{}] {} - {}", (int)e->GetEventType(), e->GetFilePath(), e->GetNewFilePath());
						}));
				}

				if (ImGui::MenuItem("Remove Watcher"))
				{
					std::filesystem::path assetsPath = ProjectManager::GetActiveProject()->GetProjectDir();
					FileWatcher::RemoveWatcher(std::filesystem::absolute(assetsPath));
				}

				ImGui::EndMenu();
			}
#endif
			ImGui::EndMainMenuBar();
		}

		if (s_ShowDemo)
			ImGui::ShowDemoWindow(&s_ShowDemo);
	}
}