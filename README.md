
# TheOdyssey

## Structure

| Path                          | Purpose                                                                                                                             |
|-------------------------------|-------------------------------------------------------------------------------------------------------------------------------------|
| _build                        | The [CMake build tree](https://cmake.org/cmake/help/latest/manual/cmake.1.html#introduction-to-cmake-buildsystems), can be deleted. |
| cmake                         | Generated [CMake](https://cmake.org/) files. May be deleted if user.cmake has not been added                                        |
| .vscode                       | See [VSCode](https://code.visualstudio.com/docs/getstarted/settings)                                                                |
| .vscode/settings.json         | Workspace specific settings                                                                                                         |
| .vscode/TheOdyssey.mplab.json | The MPLAB project file, should not be deleted                                                                                       |
| out                           | Final build artifacts                                                                                                               |

## State Machine

The robot runs a single top-level FSM (`fsm()` in `main.c`), called continuously from `main()`. Several states hand control to a sub-FSM in another file; each sub-FSM returns `1` to ask the caller to reset `stepsTaken` and `2` when it has finished.