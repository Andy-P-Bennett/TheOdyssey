#include <xc.h>
#include "BallSort.h"
#include "motor.h"
#include "Definitions.h"

#define TIME_THRESH 100 // I haven't done the calculations for this or set the timere up yet +++unique to this function+++
#define steps_to_return 450 // I don't know what this should be, I wasn't able to measure it
int sample_white;
volatile uint32_t wait_timer = 0;
volatile uint32_t wait_timer2 = 0;


enum steps cur_step_col = init; // state of collection
int CollectSample(int steps_taken, int time) {
    switch (cur_step_col) {
        case (init):
            drive(full_speed, full_speed); // right turn
            cur_step_col = center_robot; // move robot forward to center between return the troughs
            return 1; // reset step counting

        case(center_robot): // center robot on the ball collect
            if (steps_taken >= 310) { // this value needs to be increased (current value160)
                drive(-full_speed, full_speed); // move straight
                cur_step_col = turn_to_objective; // change to state of turning
                return 1; // reset step counting
            }
            return 0;
        
        case (turn_to_objective):
            if (steps_taken >= steps_in_turn) {
                drive(-full_speed, -full_speed); // move straight to collect sample
                cur_step_col = drive_to_objective; // change to state of forward motion
                return 1; // reset step counting
            }
            return 0;

        case (drive_to_objective):
            if (steps_taken >= 940) {
                drive(0, 0);
                cur_step_col = wait;
                return 1; // reset timer
            }
            return 0;
        
        case (wait):
            while(wait_timer < 400000UL) {wait_timer++;}
            drive(full_speed, full_speed); // reverse robot
            cur_step_col = drive_to_line; // change to state of returning to the line
            return 1; // reset step counting
        
        case (drive_to_line):
            if (ADC1BUF13 <= line_qrd_thresh) {
                // drive(full_speed, full_speed); I removed this because it should continue to go straight
                cur_step_col = reorientate;
                return 1;
            }
            return 0;
        
        case (reorientate):
            return return_to_line(right_align, steps_taken);
    }
}

// Adam 11/24
enum steps cur_step_ret = init; // state of sample return
int ReturnSample(int steps_taken) {
    switch (cur_step_ret) {
        case (init):
            drive(full_speed, full_speed); // move straight to return sample
            cur_step_ret = center_robot; // change to state of turning
            if(ADC1BUF11 >= sample_qrd_thresh) {sample_white = 1;}
            else{sample_white = 0;}
            return 1;

        case(center_robot):
            if (steps_taken >= 800) {
                cur_step_ret = stop_movement; // change to state of turning
                return 1; // reset step counting
            }
            return 0;
            
        case (stop_movement):
            if (!sample_white) { // check sample
                drive(-turn_speed, turn_speed); // left turn - only 
            }
            else {drive(turn_speed, -turn_speed);} // right turn
            cur_step_ret = turn_to_objective; // change to state of turning
            return 1; // reset step counting
        
        case (turn_to_objective):
            if (steps_taken >= steps_in_turn) {
                drive(-full_speed, -full_speed); // move straight to drop sample
                cur_step_ret = drive_to_objective; // change to state of forward motion
                return 1; // reset step counting
            }
            return 0;

        case (drive_to_objective):
            if (steps_taken >= steps_to_return) {
                // if (sample_white) {drive(full_speed, 0);}
                // else {drive(0, full_speed);} // left turn
                // drive(full_speed, full_speed);
                cur_step_ret = wait;
                drive(0, 0);
                return 1; // reset timer
            }
            return 0;

        case (wait):
        ////////////////////////////////////////////////////////////
            _LATB7 = 1; // turn on laser to indicate alignment
            ///////////////////////////////////////////////////
            while(wait_timer2 < 400000UL) {wait_timer2++;}
            drive(full_speed, full_speed); // reverse robot
            cur_step_ret = drive_to_line; // change to state of returning to the line
            ///////////////////////////////////////////////////////
            _LATB7 = 0; // turn off laser to indicate alignment completion
            ////////////////////////////////////////////////////////
            return 1; // reset step counting
        
        case (drive_to_line):
            if (steps_taken >= steps_in_turn) {
                // drive(full_speed, full_speed); // turn left, this could be adjusted so the robot roughly rotates about the center qrd
                cur_step_ret = reorientate;
                if (sample_white) {drive(-turn_speed, turn_speed);}
                else {drive(turn_speed, -turn_speed);}
                return 1;
            }
            return 0;
        
        case  (reorientate):
            if (steps_taken >= steps_in_turn) {
                drive(full_speed, full_speed);
                return 2;
            }
            return 0;
    }
}