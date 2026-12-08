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

volatile signed int d1;
volatile signed int d2 = 0;
enum {detect, correct} straightening_state = detect;

int straighten_in_canyon(steps_taken) { // returns 1 to reset step counter
    if (!d2) {d2 = ADC1BUF1;}
    switch (straightening_state) {
        case(detect):
            if (steps_taken >= 200) {// place holder value
                d1 = d2;
                d2 = ADC1BUF1;
                if (d1 - d2 >= 30) { // heading toward left wall
                // 21 cm is ideal distance (.55v -> 171). 18 cm is .75v -> 233
                    drive(lf_full_speed, lf_adjust_speed);
                    straightening_state = correct;
                }
                else if (d2 - d1 >= 30) { // heading toward right wall
                    drive(lf_adjust_speed, lf_full_speed);
                    straightening_state = correct;
                }
                return 1;
            }
            return 0;

        case(correct):
            if (steps_taken >= 100) {
                drive(lf_full_speed, lf_full_speed);
                straightening_state = detect;
                return 1;
            }
            return 0;
    }
}