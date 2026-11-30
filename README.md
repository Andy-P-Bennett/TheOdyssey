
# TheOdyssey
Our robot follows the following FSM as it navigates the maze:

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

### Top-level FSM (`main.c`)

```mermaid
stateDiagram-v2
    direction LR
    [*] --> line_follow : init_an(), drive full speed

    line_follow --> line_follow : no trigger / line_following_fsm()
    line_follow --> retrieve_sample : IR beacon seen (ir_right below ir_thresh) and not sample_recieved
    line_follow --> intersection : qrd_int ≥ line_qrd_thresh / drive full speed, stepsTaken = 0
    line_follow --> return_sample : sharp_right ≥ return_sharp_thresh and not sample_deposited
    line_follow --> canyon_navigation : sharp_right ≥ right_sharp_thresh and track QRDs off line and not canyon_navigated

    canyon_navigation --> canyon_navigation : no QRD on line / canyon_navigation_fsm()
    canyon_navigation --> align_left : any QRD on line and wall on right / canyon_navigated = 1
    canyon_navigation --> align_right : any QRD on line and no wall on right / canyon_navigated = 1

    retrieve_sample --> line_follow : CollectSample() == 2 / sample_recieved = 1
    return_sample --> line_follow : ReturnSample() == 2 / sample_deposited = 1

    intersection --> satellite_comm : return_to_line(left) == 2 and stepsTaken ≥ steps_in_curve and all tasks done
    intersection --> line_follow : return_to_line(left) == 2 and stepsTaken ≥ steps_in_curve and tasks remain / drive full speed

    align_right --> line_follow : return_to_line(right) == 2
    align_left --> line_follow : return_to_line(left) == 2

    satellite_comm --> satellite_comm : sharp_front below highest_sharp_thresh / line_following_fsm()
    satellite_comm --> satellite_comm : sharp_front ≥ highest_sharp_thresh / stop (aim at satellite - TODO)
```

`line_follow` checks its triggers in the order shown (sample, intersection, sample return, canyon); the first match wins. "All tasks done" means `sample_recieved`, `sample_deposited`, and `canyon_navigated` are all set.

### Line following (`Line_following_base.c`)

Transitions depend only on the current left / center / right QRD readings (B = on the black line, W = off it), so every state goes to the state that matches the pattern. If no pattern matches, the robot stays in its current state.

```mermaid
stateDiagram-v2
    direction LR
    state sense <<choice>>
    [*] --> straight
    straight --> sense
    adjust_left --> sense
    adjust_right --> sense
    turn_left --> sense
    turn_right --> sense
    sense --> straight : L=B C=W R=B
    sense --> adjust_left : L=W C=W R=B
    sense --> adjust_right : L=B C=W R=W
    sense --> turn_left : L=W C=B R=B
    sense --> turn_right : L=B C=B R=W
    stop --> straight : int=B L=B C=W R=B
```

`stop` is in the enum but unreachable: the transitions into it are commented out.

### Canyon navigation (`Canyon_navigation_base.c`)

```mermaid
stateDiagram-v2
    direction LR
    [*] --> idle
    idle --> forward : drive full speed
    forward --> left : front wall and right wall / pivot left
    forward --> right : front wall and no right wall / pivot right
    left --> forward : steps > steps_in_turn / drive full speed
    right --> forward : steps > steps_in_turn / drive full speed
```

### Sample collection — `CollectSample()` (`BallSort.c`)

```mermaid
stateDiagram-v2
    direction LR
    [*] --> stop_movement
    stop_movement --> center_robot : pivot right
    center_robot --> turn_to_objective : steps ≥ steps_in_turn / drive straight
    turn_to_objective --> drive_to_objective : steps ≥ steps_in_turn / drive straight
    drive_to_objective --> wait : sharp_front ≥ highest_sharp_thresh / stop
    wait --> drive_to_line : time ≥ TIME_THRESH / reverse
    drive_to_line --> reorientate : qrd_center ≥ line_qrd_thresh / pivot left
    reorientate --> [*] : return_to_line(left_align) == 2
```

### Sample return — `ReturnSample()` (`BallSort.c`)

```mermaid
stateDiagram-v2
    direction LR
    [*] --> init
    init --> center_robot : drive straight, read ball colour (sample_white)
    center_robot --> stop_movement : steps ≥ steps_in_turn
    stop_movement --> turn_to_objective : pivot left if black, right if white
    turn_to_objective --> drive_to_objective : steps ≥ steps_in_turn / drive straight
    drive_to_objective --> drive_to_line : steps ≥ steps_to_return / stop
    drive_to_line --> reorientate : qrd_center ≥ line_qrd_thresh / drive straight
    reorientate --> [*] : return_to_line(right_align if white, else left_align) == 2
```

### Return to line — `return_to_line()` (`motor.c`)

Used by `intersection`, `align_left`, `align_right`, and the `reorientate` step of both ball-sorting routines.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> align
    align --> turn : stepsTaken ≥ alignmentSteps / pivot toward dir, return 1
    turn --> align : stepsTaken ≥ steps_in_turn / return 2 (done)
```
