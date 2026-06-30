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



// 误差四级梯度 a<b<c<d，由 3.0 权重体系派生（不用例程的 2.3/5.5/9.5/10.3）
// a = 次内侧(最接近中线)，d = 最外侧；保证 |error| 由外到内递减、单调递增
#define ERROR_A 1       
#define ERROR_B 4     
#define ERROR_C 5        
#define ERROR_D 7.5   
#define ERROR_E 6.2  

#define BASIC_SPEED 120  

#define KP_CURVE 15
#define KD_CURVE 13

#define OSC_DETECT_WINDOW_MS 200UL
#define OSC_HOLD_MS 300UL
#define OSC_BASE_SPEED 90
#define OSC_KP 10
#define OSC_KD 6

// 转向延时（对应例程 T/G 机制）：命中最外侧/次外侧编码时额外延时，留出转向时间
#define BASIC_DELAY_MS 0        // 基础延时
#define OUTER_TURN_DELAY_MS 10   // 最外侧（T 命中）额外延时
#define INNER_TURN_DELAY_MS 10    // 次外侧（G 命中）额外延时

// 动态基速 m（对应例程 m）：居中(直道)给高基速、越偏外(弯道)给低基速
// 以 0 为基准的增量，叠加到 BASIC_SPEED 上
#define M_CENTER 10   // 0b11011 居中，直道最快
#define M_INNER  0   // 次内侧 0b10011 / 0b11001
#define M_OUTER  0    // 其余偏外编码
#define M_LOST 0

// 虚拟丢线状态：与真实 5 位传感器编码分离，只在全丢线后保持回拉方向
#define STATE_LOST_LEFT  0b100000
#define STATE_LOST_RIGHT 0b100001

int sens[5] = { SENS_4, SENS_3, SENS_2, SENS_1, SENS_0 };

// 传感器状态编码：bit0..bit4 对应 sens[0..4]，1=未压线(读到高)，0=压线
// bit0(sens[0]=SENS_0=A4) 为最左侧；0b01111(bit0=0,左侧压线) => error 为负 => 偏左
// 与原 sensWeight[0]=-3 方向一致，亦与例程 0b01111->-d 自洽

// 文件级全局：最近一次有效编码与上上次编码（对应例程 last_temp / prev_last_temp）
// 全丢线冲出赛道时沿用 last_state 编码，使 error 自带回拉方向（不再需要寻线状态机）
unsigned char last_state = 0b11011;
unsigned char prev_last_state = 0b11011;
bool is_out_of_track = false;

// 动态基速增量（对应例程 m），在 process_error 的 switch 里随 error 一起设置
int m = M_CENTER;

// 例程 delay 机制使用的全局标志：T=最外侧命中，G=次外侧命中（1 表示命中）
int T = 0;
int G = 0;

int last_osc_side = 0;
int osc_flip_count = 0;
unsigned long last_osc_flip_time = 0;
unsigned long osc_until_time = 0;

unsigned char get_sensor_state();
void process_error(unsigned char state, double& error);  // 状态判断 + 误差/动态基速计算
void pid_calc(double error, double& left_speed, double& right_speed);  // 纯 PID 计算器，完全依据 error
void pwm_ctrl(int motor, int val);
void Init();
bool is_left_state(unsigned char state);
bool is_right_state(unsigned char state);
int get_state_side(unsigned char state);
void update_oscillation_detector(unsigned char state);
bool is_oscillation_mode();

void setup() {
	// Serial.begin(9600);
  Init();
}

void loop() {
	unsigned char state = get_sensor_state();

	double error = 0;
	process_error(state, error);

	double left_speed = 0, right_speed = 0;
	pid_calc(error, left_speed, right_speed);

	// 电机控制：直接在主循环里执行
	pwm_ctrl(MOTORA, (int)left_speed);
	pwm_ctrl(MOTORB, (int)right_speed);

	// 与例程一致的 delay 机制：最外侧多停、次外侧次之
	if (T) delay(OUTER_TURN_DELAY_MS);
	if (G) delay(INNER_TURN_DELAY_MS);
  	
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

// 读 5 路传感器，转换为编码形式（参考例程：temp |= digitalRead(A[i]) << i）
unsigned char get_sensor_state() {
	unsigned char state = 0b00000;
	for (int i = 0; i < 5; i++) {
		state |= (digitalRead(sens[i]) ? 1 : 0) << i;
	}
	return state;
}

// 误差处理函数：先做脱线判断（用上两次状态），再用 switch 直接对编码赋值误差与动态基速 m
// error 通过引用输出；全丢线冲出赛道时沿用 last_state 编码，使 error 自带回拉方向
void process_error(unsigned char state, double& error) {
	// 脱线判断：连续两次落在最外侧 → 判定冲出赛道（与例程逻辑一致）
	if ((prev_last_state == 0b01111 || prev_last_state == 0b00111 || prev_last_state == 0b10111) && (last_state == 0b01111 || last_state == 0b00111)) {
		is_out_of_track = true;
	} else if ((prev_last_state == 0b11110 || prev_last_state == 0b11100 || prev_last_state == 0b11101) && (last_state == 0b11110 || last_state == 0b11100)) {
		is_out_of_track = true;
	} else if (state != 0b11111) {
		is_out_of_track = false;
	}

	// 全部未压线（丢线 0b11111）：若已判定冲出赛道则沿用上次编码，否则回正(0b11011)
	if (state == 0b11111) {
		if (is_out_of_track) {
			if (is_left_state(last_state)) {
				state = STATE_LOST_LEFT;
			} else if (is_right_state(last_state)) {
				state = STATE_LOST_RIGHT;
			} else {
				state = last_state;
			}
		} else {
			state = 0b11011;
		}
	}

	// 用 switch 直接对编码赋值误差与动态基速 m（沿用 3.0 权重体系派生的 a/b/c/d 梯度）
	// 左侧压线为负、右侧压线为正，由外到内 |error| 递减；居中基速高、偏外基速低
	switch (state) {
		case STATE_LOST_LEFT: error = -ERROR_E; m = M_LOST; break;  // 左侧丢线保持
		case 0b01111: error = -ERROR_D; m = M_OUTER;  break;  // 最左
		case 0b00111: error = -ERROR_C; m = M_OUTER;  break;
		case 0b10111: error = -ERROR_B; m = M_OUTER;  break;
		case 0b10011: error = -ERROR_A; m = M_INNER;  break;
		case 0b11011: error = 0;        m = M_CENTER; break;  // 居中
		case 0b11001: error = ERROR_A;  m = M_INNER;  break;
		case 0b11101: error = ERROR_B;  m = M_OUTER;  break;
		case 0b11100: error = ERROR_C;  m = M_OUTER;  break;
		case 0b11110: error = ERROR_D;  m = M_OUTER;  break;  // 最右
		case STATE_LOST_RIGHT: error = ERROR_E; m = M_LOST; break;  // 右侧丢线保持
		default:      error = 0;        m = M_CENTER; break;
	}

	// 设置例程 delay 机制使用的 T/G 标志（与状态判断同处）
	if (state == 0b01111 || state == 0b11110) T = 1; else T = 0;  // 最外侧
	if (state == 0b00111 || state == 0b11100) G = 1; else G = 0;  // 次外侧

  // Serial.print("state: ");
  // Serial.println(state, BIN);

	update_oscillation_detector(state);

	// 更新历史编码（last_state 为全局，供下一帧冲出判断与编码沿用）
	prev_last_state = last_state;
	last_state = state;
}

bool is_left_state(unsigned char state) {
	return state == 0b01111 || state == 0b00111 || state == STATE_LOST_LEFT;
}

bool is_right_state(unsigned char state) {
	return state == 0b11110 || state == 0b11100 || state == STATE_LOST_RIGHT;
}

int get_state_side(unsigned char state) {
	if (state == 0b01111 || state == 0b00111 || state == 0b10111 || state == 0b10011 || state == STATE_LOST_LEFT) {
		return -1;
	}
	if (state == 0b11110 || state == 0b11100 || state == 0b11101 || state == 0b11001 || state == STATE_LOST_RIGHT) {
		return 1;
	}
	return 0;
}

void update_oscillation_detector(unsigned char state) {
	unsigned long now = millis();
	int side = get_state_side(state);
	if (side == 0) {
		return;
	}

	if (last_osc_side == 0) {
		last_osc_side = side;
		osc_flip_count = 0;
		last_osc_flip_time = now;
		return;
	}

	if (side == last_osc_side) {
		if (now - last_osc_flip_time > OSC_DETECT_WINDOW_MS) {
			osc_flip_count = 0;
			last_osc_flip_time = now;
		}
		return;
	}

	if (now - last_osc_flip_time <= OSC_DETECT_WINDOW_MS) {
		osc_flip_count++;
	} else {
		osc_flip_count = 1;
	}

	last_osc_flip_time = now;
	last_osc_side = side;

	if (osc_flip_count >= 2) {
		osc_until_time = now + OSC_HOLD_MS;
	}
}

bool is_oscillation_mode() {
	return millis() < osc_until_time;
}

// 纯 PID 计算器（PD）：完全依据 error 修改左右电机速度，无状态机、无寻线分支
// 丢线时的回拉方向已由 process_error 沿用 last_state 编码、体现在 error 上
void pid_calc(double error, double& left_speed, double& right_speed) {
	static double previous_error = 0;

	double dynamic_kp = KP_CURVE;
	double dynamic_kd = KD_CURVE;
	int dynamic_base_speed = BASIC_SPEED;
	if (is_oscillation_mode()) {
		dynamic_kp = OSC_KP;
		dynamic_kd = OSC_KD;
		dynamic_base_speed = OSC_BASE_SPEED;
	}

	double derror = error - previous_error;
	double total_val = dynamic_kp * error + dynamic_kd * derror;
	previous_error = error;

	
	
	// 叠加动态基速 m：居中(直道)基速高、偏外(弯道)基速低
	left_speed = (dynamic_base_speed + m) + total_val;
	if (fabs(left_speed) < 20) {
		left_speed = left_speed > 0 ? 20 : -20;
	}
	right_speed = (dynamic_base_speed + m) - total_val;
	if (fabs(right_speed) < 20) {
		right_speed = right_speed > 0 ? 20 : -20;
	}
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
