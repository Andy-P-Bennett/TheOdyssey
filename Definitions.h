#define stepsize 4 // 1/4 step

//motor values
#define steps_in_turn 445 // this is for a pivot turn
#define steps_in_curve  445 // this is for a wide turn
#define turn_speed 1.2
#define full_speed 1.5

// line following speeds (values from the working milestone, kept separate from turn_speed/full_speed)
#define lf_full_speed   2.0
#define lf_adjust_speed 1.0 // inner wheel on a small adjustment (50%)
#define lf_turn_speed   0.6 // inner wheel on a hard turn (30%)

//threshold values
#define line_qrd_thresh 500
#define sample_qrd_thresh 800 // white ball goes low
#define front_sharp_thresh 202 // 0.65V / 3.3V = (202 / 1024), 20 cm
// #define right_sharp_thresh 170 // 3.3 * (130 / 1024) = .42V, which is about 30 cm away from the wall, per psc spec sheet
#define right_sharp_thresh 175 // 0.6V / 3.3V = 186 / 1024, 22 cm
#define return_sharp_thresh 326 // 3.3 * (326 / 1024) = 1.05V, 12 cm
#define ir_thresh 60 // 0.2V / 3.3V = 60 / 1024, for ball collection
#define sat_ir_thresh 120 //.04V/ 3.3V = 12 / 1024
#define highest_sharp_thresh 807 // 2.6V / 3.3V = 807 / 1024, 4 cm


// canyon walls are 58 cm apart
// Sample return is 20 cm from center line
// bot is 16 cm wide
// right sharp reads .55 V when centered in canyon