#include <xc.h>
#include "motor.h"
#include "Canyon_navigation_base.h"
#include "Definitions.h"


static enum can_states can = idle;
static enum can_states prev_state = idle;
#define local_right_thresh 116 // 0.375V / 3.3V = 116 / 1024, (previously 124) 30 cm (not sure the actual distance, we should test this)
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

int straighten_in_canyon(int steps_taken) { // returns 1 to reset step counter
    if (!d2) {d2 = ADC1BUF1;}
    switch (straightening_state) {
        case(detect):
            if (steps_taken >= 100) {// 100 steps is 1/8 rotation so roughly 1.375 in or 3.5  cm
                d1 = d2;
                d2 = ADC1BUF1;
                // .55 V (171) @ 21 cm (center of canyon) -- this is a value Andy and Adam measured --
                // distances can be between 0 and 38 cm
                // vary sharp jump at about 5 - 20 cm (non-linear)
                // very flat about 20+ cm (linear)
                // most likely to be about 11 - 31 cm
                // 31 is about a .1 change in voltage
                // this will be more sensative to approaching the right wall than leaving it unless we make a non-linear if statement
                // These lower values (10 and 3) work pretty well across the 100 steps
                if ((d1 - d2 >= 10) || (d2 <= 175 && d1 - d2 >= 3)) { // heading toward left wall
                    // first case is for when the robot is close to the wall and the second is for when it is further
                    drive(lf_full_speed, lf_adjust_speed);
                    straightening_state = correct;
                }
                else if (d2 - d1 >= 10) { // heading toward right wall
                    // I think it would be adventageuos to not correct until it is reasonably close to the wall so the robot is more centered
                    drive(lf_adjust_speed, lf_full_speed);
                    straightening_state = correct;
                    d1 = 0; // reset these variables for next round
                    d2 = 0;
                }
                return 1;
            }
            return 0;

        case(correct):
            if (steps_taken >= 25) {
                drive(lf_full_speed, lf_full_speed);
                straightening_state = detect;
                return 1;
            }
            return 0;
    }
}