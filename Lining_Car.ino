// 改进点
// 1. 采用了分段式PID参数，直线小幅震荡情况下kp将非常小

#include <math.h>

#define SENS_0 A4  
#define SENS_1 A3
#define SENS_2 A2
#define SENS_3 A1
#define SENS_4 A5

#define MOTORA 1  // left on the direction of car head
#define MOTORB 0  // right
#define MOTOR_ENA 10
#define MOTOR_ENB 9
#define MOTOR_N1 7
#define MOTOR_N2 6
#define MOTOR_N3 5
#define MOTOR_N4 4

#define FIRST_LEVEL_WEIGHT 1.2
#define SECOND_LEVEL_WEIGHT 3

#define BASIC_SPEED_LEFT 130  
#define BASIC_SPEED_RIGHT 130  

#define KP_CURVE 48
#define KD_CURVE 40
#define KP_STRAIGHT 30
#define KD_STRAIGHT 20

#define FIRST_CORRECT_SPEED 10
#define SECOND_CORRECT_SPEED 230

#define EASE_INDEX 0.1

int sens[5] = { SENS_0, SENS_1, SENS_2, SENS_3, SENS_4 };
double sensWeight[5] = { -SECOND_LEVEL_WEIGHT, -FIRST_LEVEL_WEIGHT, 0, FIRST_LEVEL_WEIGHT, SECOND_LEVEL_WEIGHT };

void pwm_ctrl(int motor, int val);
int get_sensor(int sensor);  // sensor output : 1 obstacled   0 not obstacled
void pidControl();
void Init();

void setup() {
	Init();
}

void loop() {

  pidControl();

}

void Init() {
	// set sensor pins
	pinMode(SENS_0, INPUT);
	pinMode(SENS_1, INPUT);
	pinMode(SENS_2, INPUT);
	pinMode(SENS_3, INPUT);
	pinMode(SENS_4, INPUT);

	// set motor pins
	pinMode(MOTOR_ENA, OUTPUT);
	pinMode(MOTOR_ENB, OUTPUT);
	pinMode(MOTOR_N1, OUTPUT);
	pinMode(MOTOR_N2, OUTPUT);
	pinMode(MOTOR_N3, OUTPUT);
	pinMode(MOTOR_N4, OUTPUT);

	// set pwm initial status
	pwm_ctrl(MOTORA, 0);
	pwm_ctrl(MOTORB, 0);
}


int get_sensor(int sensor) {
	return !digitalRead(sensor);
}


void pwm_ctrl(int motor, int val) {
	
	val = constrain(val, -255, 255);

	int pwmValue = abs(val);  

	
	if (val > 0) {
		
		if (motor == 0) {
			digitalWrite(MOTOR_N1, LOW);
			digitalWrite(MOTOR_N2, HIGH);
		} else {
			digitalWrite(MOTOR_N3, LOW);
			digitalWrite(MOTOR_N4, HIGH);
		}

	} else if (val < 0) {

		if (motor == 0) {
			digitalWrite(MOTOR_N1, HIGH);
			digitalWrite(MOTOR_N2, LOW);
		} else {
			digitalWrite(MOTOR_N3, HIGH);
			digitalWrite(MOTOR_N4, LOW);
		}

	} else {

		if (motor == 0) {
			digitalWrite(MOTOR_N1, LOW);
			digitalWrite(MOTOR_N2, LOW);
		} else {
			digitalWrite(MOTOR_N3, LOW);
			digitalWrite(MOTOR_N4, LOW);
		}

	}

	if (motor == 0) analogWrite(MOTOR_ENA, pwmValue);
	else analogWrite(MOTOR_ENB, pwmValue);
}


void pidControl() {
    double error = 0;
    static double last_error = 0;
		int status = 0; // 0 on line , 1 lost line
    static int last_status = 0;
		int activeCount = 0;
		static double ease = 1;
    double dynamic_KP = KP_CURVE;
    double dynamic_KD = KD_CURVE;


    for (int i = 0; i < 5; i++) {
        if (get_sensor(sens[i])) {
            error += sensWeight[i];
            activeCount++;
        }
    }

    if (activeCount == 0) status = 1;
				
		if (status == 0) {
				
				double derror = error - last_error;
				
				if (last_status == 1) { // 从丢线状态回到在线状态，才重置last_error，同时令这一次的derror为零(即放弃kd调节)
						last_error = 0;
						derror = 0;
				}

        if (abs(error) <= FIRST_LEVEL_WEIGHT) { // 判断为直道
            dynamic_KP = KP_STRAIGHT;
            dynamic_KD = KD_STRAIGHT;
        } else {
            dynamic_KP = KP_CURVE;
            dynamic_KD = KD_CURVE;
        }

				double total_val = dynamic_KP * error + dynamic_KD * derror;

				if (last_status == 1) ease = EASE_INDEX;
				else ease = min(1.0, ease + 0.02);

				double left_speed = ease * (BASIC_SPEED_LEFT + total_val);
				double right_speed = ease * (BASIC_SPEED_RIGHT - total_val);

				last_error = error;   
				last_status = status;

				pwm_ctrl(MOTORA, (int)left_speed);
				pwm_ctrl(MOTORB, (int)right_speed);

		}	else if (status == 1) {

				if (last_error > 0) {
							// 原本偏左，左轮加速
							pwm_ctrl(MOTORA, SECOND_CORRECT_SPEED);
							pwm_ctrl(MOTORB, FIRST_CORRECT_SPEED);
				} else if (last_error < 0) {
							// 原本偏右
							pwm_ctrl(MOTORA, FIRST_CORRECT_SPEED);
							pwm_ctrl(MOTORB, SECOND_CORRECT_SPEED);
				} else {
							pwm_ctrl(MOTORA, 0.6 * BASIC_SPEED_LEFT);
							pwm_ctrl(MOTORB, 0.6 * BASIC_SPEED_RIGHT);
				}
				// 不更新last_error
				last_status = status;
		}
}
