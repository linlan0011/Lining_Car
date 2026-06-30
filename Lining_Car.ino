// this is the first version of Lining car project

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

#define FIRST_LEVEL_WEIGHT 1
#define SECOND_LEVEL_WEIGHT 3

#define BASIC_SPEED_LEFT 120  
#define BASIC_SPEED_RIGHT 120  

#define KP 35
#define KD 35

#define EASE_INDEX 0.3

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
			
				double total_val = KP * error + KD * derror;

				if (last_status == 1) ease = EASE_INDEX;
				else ease = min(1.0, ease + 0.02);

				double left_speed = ease * (BASIC_SPEED_LEFT + total_val);
				double right_speed = ease * (BASIC_SPEED_RIGHT - total_val);

				last_error = error;   
				last_status = status;

				pwm_ctrl(MOTORA, (int)left_speed);
				pwm_ctrl(MOTORB, (int)right_speed);

		}	else if (status == 1) {

				error = last_error;
				double total_val = KP * error;
				double left_speed = (BASIC_SPEED_LEFT + total_val);
				double right_speed = (BASIC_SPEED_RIGHT - total_val);
				   
				pwm_ctrl(MOTORA, (int)left_speed);
				pwm_ctrl(MOTORB, (int)right_speed);

				// 不更新last_error
				last_status = status;
		}
}
