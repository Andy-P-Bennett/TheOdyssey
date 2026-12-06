#include <xc.h>
#include "motor.h"
#include "Canyon_navigation_base.h"
#include "Definitions.h"


static enum can_states can = idle;
static enum can_states prev_state = idle;
#define local_right_thresh 124 // 0.4V / 3.3V = 124 / 1024, 30 cm
#define SIDE_WALL(x) ((x) > local_right_thresh)
#define FRONT_WALL(x) ((x) > front_sharp_thresh)

int canyon_navigation_fsm(int steps) {
    int sharp_front = ADC1BUF0;
    int sharp_right = ADC1BUF1;

    switch (can) {
        case (forward):
            prev_state = forward;
            if (steps > 1200) {
                if ((FRONT_WALL(sharp_front)) && (SIDE_WALL(sharp_right))) {
                //runs into a wall and has a wall on the right
                    can = left; //turn 90 degrees left
                    drive(-turn_speed, turn_speed); //turn left
                    return 1; //reset steps to 0
                }
                else if ((FRONT_WALL(sharp_front)) && (!SIDE_WALL(sharp_right))) {
                    //runs into a wall and has a wall on the left
                    can = right; //turn 90 degrees right
                    drive(turn_speed, -turn_speed); //turn right
                    return 1; //reset steps to 0;
                }
            }
        return 0; //keep counting steps until 90 degree turn is complete

        case (left):
            prev_state = left;
            if (steps > steps_in_turn) {
            //90 degree left turn
                can = forward; //complete turn and continue forward
                drive(lf_full_speed, lf_full_speed);
                return 1; //reset steps to 0
            }
        return 0; //keep counting steps until 90 degree turn is complete

        case (right):
            prev_state = right;
            if (steps > steps_in_turn) {
            //90 degree right turn
                can = forward; //complete turn and continue forward
                drive(lf_full_speed, lf_full_speed);
                return 1; //reset steps to 0
            }
        return 0; //keep counting steps until 90 degree turn is complete

        case (idle):
            prev_state = idle;
            can = forward; //complete turn and continue forward
            drive(lf_full_speed, lf_full_speed);
            return 1; //reset steps to 0
        }
        return 0; //keep counting steps until 90 degree turn is complete
}