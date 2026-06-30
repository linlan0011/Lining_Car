
float Kp, Kd;                                 //pid弯道参数参数
float error = 0, P = 0,  D = 0, PID_value = 0;  //pid直道参数
float previous_error = 0, previous_I = 0;             //误差值
static int initial_motor_speed = 193;                 //此处值为0-255的值，受电池电压影响，需要自己调试
int A[5] = { 19, 18, 17, 16, 15 };
const float I_MAX = 10.0;  // I项上限，根据实际情况调整
float G=1;
double L, R;
float a, b, c, d, p, m;
int ena = 5;
int enb = 10;
int T = 1;
// 新增：保存状态的变量
unsigned char last_temp = 0b11011;       // 上一次的传感器状态
unsigned char prev_last_temp = 0b11011;  // 上上次的传感器状态
bool is_out_of_track = false;            // 是否冲出赛道标志

void setup() {
  pinMode(6, OUTPUT);
  pinMode(7, OUTPUT);
  pinMode(8, OUTPUT);
  pinMode(9, OUTPUT);

  pinMode(ena, OUTPUT);
  pinMode(enb, OUTPUT);

  pinMode(A1, INPUT);
  pinMode(A2, INPUT);
  pinMode(A3, INPUT);
  pinMode(A4, INPUT);
  pinMode(A5, INPUT);
}

void loop() {
  Kp = 15.935;
  Kd =78.58;  
  m = 0;
  a = 2.3, b = 5.5, c = 9.5, d = 10.3, p = 1;
  trac_run();
}


void trac() {
  unsigned char temp = 0b00000;  //临时变量用于新一轮采集
  for (int i = 0; i < 5; i++)
    temp |= digitalRead(A[i]) << i;  //轮询5个传感器输出，并将查询结果转换为编码形式
  if ((prev_last_temp == 0b01111 || prev_last_temp == 0b00111) && (last_temp == 0b01111)) {
    is_out_of_track = true;
  } else if ((prev_last_temp == 0b11110 || prev_last_temp == 0b11100) && (last_temp == 0b11110)) {
    is_out_of_track = true;
  } else if (temp != 0b11111) {
    is_out_of_track = false;
  }
  if (temp == 0b11111) {
    if (is_out_of_track) {
      temp = last_temp;
    } else {
      temp = 0b11011;
    }
  }

  switch (temp) {
    case 0b01111: error = -d, m = 9; break;
    case 0b00111: error = -c, m = 9; break;
    case 0b10111: error = -b, m = 9; break;
    case 0b10011: error = -a, m = 10; break;
    case 0b11011: error = 0, m =11; break;
    case 0b11001: error = a, m = 10; break;
    case 0b11101: error = b, m = 9; break;
    case 0b11100: error = c, m = 9; break;
    case 0b11110: error = d, m = 9; break;
    default: p = 0; break;
  }

  // 更新状态
  prev_last_temp = last_temp;
  last_temp = temp;
  if (temp == 0b01111 || temp == 0b11110 ) {
    T = 0;
  } else {
    T = 1;
  }
  if (temp == 0b00111 || temp == 0b11100 ) {
    G = 0;
  } else {
    G = 1;
  }
}

void pid() {
  P = error;
  I = I + error;
  if (I > I_MAX) I = I_MAX;
  else if (I < -I_MAX) I = -I_MAX;

  D = error - previous_error;
  PID_value = (Kp * P) + (Ki * I) + (Kd * D);
  previous_error = error;
}

void trac_run() {
  trac();
  pid();
  L = p * (initial_motor_speed + PID_value + m-10);
  R = p * (initial_motor_speed - PID_value + m);
  if (abs(L) > 255) L = L / abs(L) * 255;
  if (abs(R) > 255) R = R / abs(R) * 255;
  if (abs(L) == 0) L = 1;
  if (abs(R) == 0) R = 1;
  motor();
}

void motor() {
  if (L > 0 && R > 0)
    analogWrite(enb, L),
      analogWrite(ena, R),
      motordir(0, 1, 1, 0);
  else if (-L > 0 && -R > 0)
    analogWrite(enb, -L),
      analogWrite(ena, -R),
      motordir(1, 0, 0, 1);
  else if (-L > 0 && R > 0)
    analogWrite(enb, -L),
      analogWrite(ena, R),
      motordir(0, 1, 0, 1);
  else if (L > 0 && -R > 0)
    analogWrite(enb, L),
      analogWrite(ena, -R),
      motordir(1, 0, 1, 0);
  else
    motordir(0, 0, 0, 0);

  
  if(T==0){
    delay(11.9);
  }
  if(G==0){
    delay(3);
  }

  delay(5);
}

void motordir(int out1, int out2, int out3, int out4)  //输入1 0，控制方向
{
  digitalWrite(6, out1);
  digitalWrite(7, out2);
  digitalWrite(8, out3);
  digitalWrite(9, out4);
}