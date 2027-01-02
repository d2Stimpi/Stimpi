# In-code analysis

Results of the `TODO-AI: [analysis]` comments. See `CLAUDE.md` for the rules.

## 2027-01-02: Cheaper check for unsaved scene changes

- **Where:** `Stimpi/src/Stimpi/Scene/SceneManager.cpp`, `SceneManager::HasUnsavedChanges`
- **Comment:** `[analysis] The m_SavedScene can be a large string, it would be better to track this with last modified timestamp or similar.`

**Conclusion:** keep the comparison for now. The size of the string is not a problem, and a file timestamp can't answer the question. The real cost is serializing the scene, which only matters if the check is ever done every frame.

### How it works now

`m_SavedScene` is the scene as YAML text, taken when it is loaded or saved, only in the Editor. `HasUnsavedChanges` serializes the active scene again and compares the two. Its only caller is `ExportWindow::UpdateUnsavedChanges`, which runs when the export window gets the focus, when its file list is updated, and when an export starts. It does not run every frame.

### Cost

Measured in a Debug build, as the average of 50 calls. Release was not measured.

| Scene | YAML size | `HasUnsavedChanges` |
|---|---|---|
| `DemoScene.d2s` | 31 KB | 39 ms |
| `DemoScene.d2s` + 1000 entities with a `CircleComponent` | 378 KB | 469 ms |

The memory is small even for the large scene. The time grows with the scene, and nearly all of it should be the YAML serialization, since comparing strings of this size is cheap.

### Options

| Option | Memory | Time | Detects all saved changes |
|---|---|---|---|
| Compare the text (now) | Size of the YAML | Serialization | Yes |
| Last write time of the file | None | Very low | **No** |
| Hash of the text | 8 bytes | Serialization | Yes, except for a very unlikely collision |
| Dirty flag or change counter | None | Very low | Only if every edit sets it |

- **File timestamp:** it changes when the file is written, not when the scene is edited in memory. It would only help with another question: was the file changed outside of the Editor?
- **Hash:** saves the memory but not the time, so it solves the smaller problem.
- **Dirty flag:** the only one that is much faster, but there is no single place where all edits pass. Panels write directly to the components, for example the dropped texture in `SceneHierarchyWindow.cpp` (`component.m_TextureAssetHandle = handle`), and not every edit goes through `CommandStack`. A forgotten place would mean that an export silently uses an old scene. An undo back to the saved state would also still count as a change, unless the flag is tied to the position in the `CommandStack`.

### If it is needed later

A check every frame, such as a `*` in the window title, would need a change counter in `Scene`. First route all edits through `CommandStack` or one "scene changed" call, then keep the text comparison for the export as the exact check.
