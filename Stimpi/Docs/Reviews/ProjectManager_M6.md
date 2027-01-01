# Code review: games without Visual Studio (M6)

| | |
|---|---|
| Branch | `ProjectManager`, local |
| Design | [ProjectExporter.md](../Ideas/ProjectExporter.md), problems P1, P6 and P7 |
| Reviewed | 1 January 2027, by a separate Claude agent that didn't write the code. It changed nothing in the repo, and ran copies of an exported game |
| Result | 6 findings, none of them high: 4 fixed, 2 partly fixed |

Previous review: [ProjectManager_M5.md](ProjectManager_M5.md)

## Commits

| Commit | Content |
|---|---|
| `fda4b19` | Reviewed: Quick Save is disabled while a scene is played |
| `e8c3888` | Reviewed: yaml-cpp for each configuration, no console, VC++ runtime |
| `8b615c1` | Fixes for this review, not reviewed again |

## Findings

| # | Severity | Finding | New? | Status |
|---|---|---|---|---|
| 1 | Medium | Without OpenGL 3.3 the game crashes without a message | No, but there is no console any more | Fixed |
| 2 | Medium to low | Other fatal errors are not shown either: a missing Mono file, a missing starting scene, an exception while playing | No, but there is no console any more | Partly fixed: these are shown. Other errors are only in the log, which a player doesn't see. A log file would help |
| 3 | Low | `Runtime.exe > log.txt` gives an empty file in PowerShell | New | Fixed, the comment names a command for both |
| 4 | Low | The export test fails if there is an old build of another configuration | New | Fixed |
| 5 | Low | `Save > Scene...` can also write the played scene over its file | No | Fixed |
| 6 | Low | `yaml-cppd.dll` in `Editor/` and `Application/`, and `yaml-cpp.dll` in `Stimpi/`, are in git but not used. A comment about the console is not true any more | Partly | Comment fixed. The DLLs are **open**, they are older files |

## Checks

- Debug, Release, Dist and the web build are built. 151 tests pass in Debug and in Release.
- Release and Dist games were played from a copy, with only Windows in `PATH`. They load no DLLs except for their own and those of Windows.
- Copies of the game without OpenGL, `mscorlib.dll` and the starting scene show an error.
- **Not tried: Windows Sandbox or another PC.** The sandbox isn't enabled on the dev PC.
- `Application` can't be built. That was the case before this branch.
