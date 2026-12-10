#include "xc.h"
#include "motor.h"
#include "Line_following_base.h"
#include "AnalogInitialization.h"
#include "Canyon_navigation_base.h"
#include "BallSort.h"
#include "Definitions.h"
#pragma config FNOSC = FRC //8 MHz oscillator
#pragma config FWDTEN = OFF // Disable watchdog timer while testing
#pragma config OSCIOFNC = OFF   // OSCO pin is RA3 (I/O), not CLKO - otherwise pin 8 is possessed

#define BLACK(x) ((x) > line_qrd_thresh)
#define WHITE(x) ((x) < line_qrd_thresh)

volatile int stepsTaken = 0;

void __attribute__((interrupt, no_auto_psv)) _OC3Interrupt(void) {
    _OC3IF = 0; // Clear the interrupt flag
    stepsTaken++;
}

enum primary_state {line_follow, canyon_navigation, canyon_align, retrieve_sample, return_sample, satellite_comm, intersection, align_right, align_left, check_for_wall};
enum primary_state ps = line_follow;

int time = 0; // set up timer this is just a place holder
volatile int sample_recieved = 0; // use these as checks for returning to transmit
volatile int sample_deposited = 0;
volatile int canyon_navigated = 0;
volatile int highest_ir_read = 0;
volatile int highest_ir_pwm = 499;
volatile int target_acquired = 0;

// Returns 1 once `condition` has been true for `needed` ADC scans in a row.
int debounce(unsigned char *count, int condition, int new_scan, unsigned char needed) {
    if (new_scan) {
        if (condition) { if (*count < 255) (*count)++; }
        else *count = 0;
    }
    return (*count >= needed);
}

#define CANYON_EXIT_SCANS 10
static unsigned char canyon_exit_count = 0;

#define LF_INT_SCANS 7
static unsigned char lf_int_count = 0;

volatile int white_ball = 0;

#define SAT_STOP_SCANS 5
static unsigned char sat_stop_count = 0;
static int sat_stopped = 0;

void fsm(void) {
    int sharp_front = ADC1BUF0; // pin 2
    int sharp_right = ADC1BUF1; // pin 3
    int qrd_right = ADC1BUF4; // pin 6
    int qrd_center = ADC1BUF13; // pin 7
    int qrd_left = ADC1BUF14; // pin 8
    int qrd_int = ADC1BUF12; // pin 15
    int qrd_sample = ADC1BUF11; // pin 16
    int ir_right = ADC1BUF10; // pin 17
    int ir_top = ADC1BUF9; // pin 18

    int new_scan = _AD1IF;
    if (new_scan) { _AD1IF = 0; }

    int any_white = (qrd_left <= line_qrd_thresh) || (qrd_right <= line_qrd_thresh) ||
                (qrd_center <= line_qrd_thresh) || (qrd_int <= line_qrd_thresh);

    int two_white = ((qrd_left <= line_qrd_thresh) && (qrd_right <= line_qrd_thresh)) ||
                ((qrd_left <= line_qrd_thresh) && (qrd_center <= line_qrd_thresh)) ||
                ((qrd_right <= line_qrd_thresh) && (qrd_center <= line_qrd_thresh));

    int intersect = (qrd_int <= line_qrd_thresh);

    int cs; // collect sample
    int rs; // return sample
    int inter; // intersection
    int ar; // align right
    int al; // align left

    if (sample_recieved && WHITE(qrd_sample)) {
        white_ball++;
    }

    switch(ps) {
        // Adam 11/24
        case(line_follow):

            if (ir_right < ir_thresh && !sample_recieved) { // identify if sample is ready to be recieved
                ps = retrieve_sample;
            }
            else if (debounce(&lf_int_count, intersect, new_scan, LF_INT_SCANS)) { // identify if intersection
                // _LATB7 = 1; 
                lf_int_count = 0;
                drive(full_speed, full_speed);
                stepsTaken = 0;
                ps = intersection;
            }
            else if (sample_recieved && !sample_deposited && !canyon_navigated && (sharp_right >= return_sharp_thresh)) { // we do have sample, check what kind of wall it is (close canyon or ball bin)
                ps = check_for_wall;
                drive (0.8, 0.8);
                stepsTaken = 0;
                while (stepsTaken < 800) {}
                drive (0.8, -0.8);
                stepsTaken = 0;
            }

            else if (sharp_right >= return_sharp_thresh && sample_recieved && !sample_deposited && (WHITE(qrd_right) || WHITE(qrd_left) || WHITE(qrd_center))) { // sensed an object close enough to be the ball bins 
                ps = return_sample;
            }
            else if (sharp_right <= return_sharp_thresh && sharp_right >= right_sharp_thresh && (BLACK(qrd_right) && BLACK(qrd_left) && BLACK(qrd_center)) && !canyon_navigated) { // no more line, have not yet done canyon
                stepsTaken = 0;
                ps = canyon_align; // this step runs prior to canyon nav to get the robot aligned
                drive(lf_full_speed, lf_full_speed);
            }
            else {
                line_following_fsm();}
            break;
        
        case (canyon_align):
            if (sharp_front >= 102 || sharp_right <= 102) {
                ps = canyon_navigation;
                stepsTaken = 1000; // this prevents the robot running into the wall and still permits us to have the higher step count in the canyon navigation fsm
                drive(lf_full_speed, lf_full_speed);
            }
            else if (straighten_in_canyon(stepsTaken)) {stepsTaken = 0;}
            break;


        case (canyon_navigation): // switch to line following if any track qrd senses the white line, voltage goes low
            if (debounce(&canyon_exit_count, two_white, new_scan, CANYON_EXIT_SCANS)) {
                // _LATB7 = 1; // turn on laser when leaving canyon
                if (sharp_right >= right_sharp_thresh) {ps = align_left;} // turn left if wall on right
                else {ps = align_right;} // turn right if no wall on right
                stepsTaken = 0;
                drive(full_speed, full_speed);
                canyon_navigated = 1; // notes that the canyon portion is complete
            }
            else if (canyon_navigation_fsm(stepsTaken)) {stepsTaken = 0;} // will not run canyon nav if the QRDs pick up the line
            break;

        // Adam 11/24
        case(retrieve_sample):
            cs = CollectSample(stepsTaken, time);
            if (cs == 1) {
                stepsTaken = 0;
                time = 0;
            }
            else if (cs == 2) {
                reset_line_following_fsm();
                ps = line_follow;
                sample_recieved = 1;
            }
            break;

        // Adam 11/24
        case(return_sample):
            rs = ReturnSample(stepsTaken, white_ball);
            if (rs == 1) {
                stepsTaken = 0;
                time = 0;
            }
            else if (rs == 2) {
                reset_line_following_fsm();
                ps = line_follow;
                sample_deposited = 1;
            }
            break;

        // Adam 11/24
        case(satellite_comm):
            if (!sat_stopped) {
                if (debounce(&sat_stop_count, sharp_front >= 150, new_scan, SAT_STOP_SCANS)) {
                    drive(0, 0);          // called once
                    sat_stopped = 1;
                }
                else {
                    line_following_fsm();
                }
            }
            else if (!target_acquired) {
                if (ir_top > highest_ir_read) {
                    highest_ir_read = ir_top;
                    highest_ir_pwm = OC1R;
                }
                if (OC1R < 999) {
                    OC1R++;
                    for (int i = 0; i <= 1000; i++) {}
                }
                else {
                    OC1R = highest_ir_pwm;
                    _LATB7 = 1;
                    target_acquired = 1;
                }
            }
            break;

        // Adam 11/24
        case(intersection):
            inter = return_to_line(left, stepsTaken);
            if (inter == 1) {
                stepsTaken = 0;
            }
            else if (inter == 2) {
                if (sample_recieved && sample_deposited && canyon_navigated) { // this is the statement to check if the course is complete
                    ps = satellite_comm;
                    reset_line_following_fsm();
                    drive(full_speed, full_speed);
                }
                else {
                    reset_line_following_fsm();
                    ps = line_follow;
                    drive(full_speed, full_speed);
                }
            }
            break;
        
        // Adam 11/24
        case(align_right):
            ar = return_to_line(right, stepsTaken);
            if (ar == 1) {
                stepsTaken = 0;
            }
            else if (ar == 2) {
                reset_line_following_fsm();
                ps = line_follow;
            }
            break;
        
        //Adam 11/24
        case(align_left):
            al = return_to_line(left, stepsTaken);
            if (al == 1) {
                stepsTaken = 0;
            }
            else if (al == 2) {
                reset_line_following_fsm();
                ps = line_follow;
            }
            break;

        case(check_for_wall):
            if (stepsTaken >= steps_in_turn) {
                if (sharp_front >= front_sharp_thresh) {ps = canyon_align;}
                else {ps = return_sample;}
                drive(-0.8, 0.8);
                stepsTaken = 0;
                while (stepsTaken < steps_in_turn) {}
                drive (-0.8, -0.8);
                stepsTaken = 0;
                while (stepsTaken < 800) {}
                drive (full_speed, full_speed);
            }
            break;
    }
}

int main(void) {    
    ANSA = 0;
    TRISA = 0;
    LATA = 0;
    ANSB = 0;
    TRISB = 0;
    LATB = 0;
    _RCDIV = 0;

    TRISBbits.TRISB9 = 0; //pin 13 DO - Left Stepper dir pin
    TRISBbits.TRISB8 = 0; // pin 12 DO - Right Stepper dir pin
   
    //Left stepper PWM setup
    OC3CON1 = 0;
    OC3CON2 = 0;
    
    OC3CON1bits.OCTSEL = 0b000; //select timer 2 for left stepper pwm
    T2CONbits.TCKPS = 0b10; //prescaler 64:1 ~ 62.5kHz, 16 us per tick
    T2CONbits.TON = 1; //turn on timer 2
    OC3CON2bits.SYNCSEL = 0b11111;
    OC3CON2bits.OCTRIG = 0;
    
    OC3RS = 19999; //set the period - 8000000/2 = 4000000, 
    // we want 200hz for full step 1 rev/s- 4000000/200 - ~19,999
    OC3R = OC3RS/2; //default 50% DC for half DC
    OC3CON1bits.OCM=  0b000; // Start PWM on pin 14. Set to 0 to stop PWM. 
    
   _OC3IP = 4; // Select the Left Stepper interrupt priority
   _OC3IE = 1; // Enable the OC3 interrupt
   _OC3IF = 0; // Clear the interrupt flag

    //Right stepper PWM setup
    OC2CON1 = 0;
    OC2CON2 = 0;
    
    OC2CON1bits.OCTSEL = 0b000; //select timer 2 for right stepper pwm
    OC2CON2bits.SYNCSEL = 0b11111;
    OC2CON2bits.OCTRIG = 0;
    
    OC2RS = 19999; //set the period - 8000000/2 = 4000000, //old math, but overwritten anyway
    // we want 200hz for full step 1 rev/s- 4000000/200 - ~19,999
    OC2R = OC2RS/2; //default 50% DC for half DC
    OC2CON1bits.OCM=  0b000; // Start PWM on pin 4. Set to 0 to stop PWM. 

    //set up PWM for servo
    OC1CON1 = 0;
    OC1CON2 = 0;

    OC1CON1bits.OCTSEL = 0b001;  //select timer 3
    T3CONbits.TCKPS = 0b01; //prescaler 8:1 
    T3CONbits.TON = 1; //turn on timer 3
    OC1CON2bits.SYNCSEL = 0b11111;  //OC1 module is sync source
    OC1CON2bits.OCTRIG = 0; //synchronize per syncsel
    OC1RS = 9999; // 20 ms period for servo, 50 Hz (4000000/(50 * 8) = 10000, -1 for OCxRS)
    OC1R = 499; // should range 499 (1 ms) to 999 (2 ms)
    
    OC1CON1bits.OCM = 0b110; // Start PWM on pin 14. Set to zero to disable.

    init_an();
    // wait using while loop to let circuit settle - init voltage spikes may impact sensor readings
    volatile uint32_t wait_timer = 0;
    while(wait_timer < 200000UL) {wait_timer++;}
    drive(full_speed, full_speed);
    // _LATB7 = 1; // turn on laser
    while (1) {fsm();}
    // while (1) {line_following_fsm();}
}