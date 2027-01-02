# In-code actions

Log of the `TODO-AI: [action]` comments that were done. See `CLAUDE.md` for the rules.

## 2027-01-02: Move `ImportTexture` to `TextureImporter`

- **Where:** `Stimpi/src/Stimpi/Asset/AssetManagerEditor.h`, `AssetManagerEditor::ImportTexture`
- **Comment:** `[action] This method should go to TextureImporter class`

**Done**
- `AssetManagerEditor::ImportTexture(filePath)` is now the static `TextureImporter::ImportTextureFile(assetManager, filePath)`. Its helper `HasSameContent` is now `FileSystem::HasSameContent` (`Utils/SystemUtils.h`), with its own test. The behaviour is the same.
- It has a new name because `TextureImporter::ImportTexture` already exists. An overload would make its use in the importer table of `AssetImporter.cpp` ambiguous.
- The asset manager is a parameter, so it also works for a project that isn't the active one, as in the tests.
- `AssetManagerEditor` got two public methods that the importer needs: `GetAssetsDir()` and `IsInAssetsDir(filePath)`.
- Updated the callers: `SceneHierarchyWindow.cpp` and `ProjectTest.cpp`.

**Checked:** `Editor` and `Testing` build in Debug, and all tests pass. The texture button in the Editor was not tried by hand.

## 2027-01-02: Move `MessagePopup` to its own class

- **Where:** `Editor/src/Gui/MainMenuBar.cpp`, `MessagePopup`
- **Comment:** `[action] Move the MessagePopup to its own class in Components folder and adapt it to be reusable where needed later on.`

**Done**
- New class `MessagePopup` in `Editor/src/Gui/Components/`. `MessagePopup::Show(message)` can be called from anywhere in the Editor. `MainMenuBar.cpp` uses it for all its messages.
- `EditorLayer` renders it instead of `MainMenuBar`, since it doesn't belong to the menu anymore.
- Changed for the reuse: several messages are shown one after another, where a new one replaced the old one before. The same message is not added again while it is waiting. A message waits until another open popup is closed, because opening it would close that one.

**Checked:** `Editor` builds in Debug. The order of messages, the duplicates and the waiting were checked with a small temporary ImGui program without a window. It was not tried by hand in the Editor.

## 2027-01-02: Move `GetGameDir` to a helper file

- **Where:** `Runtime/src/RuntimeApplication.cpp`, `GetGameDir`
- **Comment:** `[action] move this method to a helper file withing the Runtime project`

**Done:** moved to `Runtime/src/RuntimeUtils.h/.cpp`, without changes to the code.

**Checked:** see the next entry.

## 2027-01-02: Move the reading of the window configuration

- **Where:** `Runtime/src/RuntimeApplication.cpp`, `ReadWindowConfiguration`
- **Comment:** `[action] move the config reading related method outside of this file, also within the Runtime project. It returns a window configuration that application will use to configure the window.`

**Done:** moved to `Runtime/src/RuntimeConfig.h/.cpp`. It returns the `WindowConfiguration`, and `CreateApplication` passes it to `Window::SetWindowConfiguration`.

**Checked (both Runtime entries):** `Runtime` builds in Debug, and its files compile in Dist. An exported game starts from its own folder and with `--game-dir`, with the title and size of its `config.ini`, and with the default size if the one in the file is invalid. The web build was not run. It finds the new files by pattern (`Runtime/src/*.cpp`).
