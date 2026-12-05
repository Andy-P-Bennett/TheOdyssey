#include "xc.h"
#include "motor.h"
#include <stdlib.h>
#include <math.h>
#include "Definitions.h"

#define FCY_HZ 4000000.0f
#define TIMER_HZ (FCY_HZ/64.0f) // 62.5 kHz with 1:64 prescaler
#define STEPS_PER_REV 800.0f
#define MAX_SPEED 3.0f
#define MIN_SPEED 0.005f // rev/sec, slowest speed we can do with 16 bit timer
#define MAX_TICKS_PER_SEC (STEPS_PER_REV * MAX_SPEED) // 600 ticks/sec
#define PI 3.14159265f
#define WHEEL_DIAMETER 0.1f // in meters
#define IWD 0.05f // in meters, inter-wheel distance

void drive(float speed_left, float speed_right) {
    // tank drive style stepper control - give values in rev/s
    // max speed is ~3 rev/s with 1.8 degree per pwm osc - 200 ticks per rev in full step mode
    // T2/3 1:64 prescalar 62.5kHz, 16 us per tick. 200 tick * ~3 rev/s = 600 ticks/sec (max speed from signal generator)
    // 62500 / 600 =  104.167, this is period for max speed ~ less period is faster speed
    // 62500 / ? = 65534 -> ? = 0.954 hz (steps/sec)-> 0.954 steps/sec / 200 steps/rev = 
    // 0.00477 rev/sec, this is the slowest speed we can do with 16 bit timer
    float period1, period2;

    // Disable motors synchronously
    OC3CON1bits.OCM=  0b000;
    OC2CON1bits.OCM=  0b000;
    // constrain speed values to be within the min/max range
    if (fabsf(speed_left) < MIN_SPEED) {speed_left = 0;}
    else if (speed_left > MAX_SPEED) {speed_left = MAX_SPEED;}
    else if (speed_left < -MAX_SPEED) {speed_left = -MAX_SPEED;}
    if (fabsf(speed_right) < MIN_SPEED) {speed_right = 0;}
    else if (speed_right > MAX_SPEED) {speed_right = MAX_SPEED;}
    else if (speed_right < -MAX_SPEED) {speed_right = -MAX_SPEED;}

    // set the direction pins and pwm period for each stepper
    if (speed_left < 0) {_LATB9 = 0;} else {_LATB9 = 1;}
    period1 = TIMER_HZ / (STEPS_PER_REV * fabsf(speed_left));
    if (period1 > 65535.0f) {period1 = 65535.0f;};
    OC3RS = (unsigned int) (period1);
    OC3R = OC3RS/2;

    // set the direction pins and pwm period for each stepper
    if (speed_right < 0) {_LATB8 = 1;} else {_LATB8 = 0;}
    period2 = TIMER_HZ / (STEPS_PER_REV * fabsf(speed_right));
    if (period2 > 65535.0f) {period2 = 65535.0f;};
    OC2RS = (unsigned int) (period2);
    OC2R = OC2RS/2;

    // ensure motors start at the same time
    if (speed_left) {OC3CON1bits.OCM = 0b110;} else {OC3CON1bits.OCM = 0b000;};
    if (speed_right) {OC2CON1bits.OCM = 0b110;} else {OC2CON1bits.OCM = 0b000;};
};

// void drive_ramp()

void drive_mps(float left_ms, float right_ms) {
    // conversion layer to drive motors in m/s instead of rev/s
    float k = 1.0f / (PI * WHEEL_DIAMETER);   // m/s -> rev/s conversion factor
    drive(left_ms * k, right_ms * k);
};

void arcade_drive(float velocity, float turn_rate) {
    // velocity in m/s, turn_rate in rad/s - assumed left turn positive 
    // base velocity, +- r*w, where r = IWD/2, depending on L/R
    drive_mps(velocity - turn_rate * (IWD/2.0f), 
              velocity + turn_rate * (IWD/2.0f));
}

enum {turn, align} cur = align; // turn: from perp to parallel to line, align: move so wheels are over line instead of the QRDs
int alignmentSteps = 95 * stepsize; // 7" from qrd to wheel, 3.5" dia. wheel
int return_to_line(enum return_direction dir, int stepsTaken) {//assume qrds are on line and needs to rotate 90 and end on line
    switch(cur) {
        case(align): // drives staight until wheels are over line, then turns to have the qrds on the line
            if (stepsTaken >= alignmentSteps){
                if (dir == right_align){drive(turn_speed, -turn_speed);}
                else {drive(-turn_speed, turn_speed);}
                cur = turn;
                return 1;
            }
            return 0;
        
        case(turn):
        ////////////////////////////////////////////////////////////
            _LATB7 = 1; // turn on laser to indicate alignment
            ///////////////////////////////////////////////////
            // if (stepsTaken >= steps_in_turn) {
            if (ADC1BUF13 <= line_qrd_thresh) { // if the center qrd sees the line, we are done
                cur = align;
                ///////////////////////////////////////////////////////
                _LATB7 = 0; // turn off laser to indicate alignment completion
                ////////////////////////////////////////////////////////
                drive(0,0);
                // volatile uint32_t wait_timer = 0;
                // while(wait_timer < 500000UL) {wait_timer++;}
                return 2;
            }
            return 0;
    } 
}

// you can delete this line