// Motor pins
#define DIR1  PB12
#define PWM1  PA8
#define DIR2  PB13
#define PWM2  PA9

// Encoder pins
#define ENC_L_A PA0
#define ENC_L_B PA1
#define ENC_R_A PA2
#define ENC_R_B PA3

#define LED PC13

// ---- Robot parameters ----
const float WHEEL_RADIUS = 0.037;     // meters (CHANGE THIS)
const float TPR_LEFT  = 17350.0;
const float TPR_RIGHT = 17350.0;

// PID gains (start conservative)
float Kp = 55.0;
float Ki = 0.8;
float Kd = 0.0;

// PID limits
const float PWM_LIMIT = 255;


volatile long left_ticks = 0;
volatile long right_ticks = 0;

// ---- Encoder bookkeeping ----
long prev_left_ticks = 0;
long prev_right_ticks = 0;

// ---- Velocity ----
float v_left_meas = 0;
float v_right_meas = 0;
float v_left_target = 0;
float v_right_target = 0;

// ---- PID state ----
float err_l = 0, err_r = 0;
float sum_l = 0, sum_r = 0;
float last_err_l = 0, last_err_r = 0;

// ---- PWM output ----
float pwm_l = 0;
float pwm_r = 0;

// ---- Timing ----
unsigned long last_pid_time = 0;
const unsigned long PID_DT_MS = 20;   // 50 Hz control loop


void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  pinMode(DIR1, OUTPUT);
  pinMode(PWM1, OUTPUT);
  pinMode(DIR2, OUTPUT);
  pinMode(PWM2, OUTPUT);
  pinMode(LED, OUTPUT);


  pinMode(ENC_L_A, INPUT_PULLUP);
  pinMode(ENC_L_B, INPUT_PULLUP);
  pinMode(ENC_R_A, INPUT_PULLUP);
  pinMode(ENC_R_B, INPUT_PULLUP);

  attachInterrupt(digitalPinToInterrupt(ENC_L_A), leftEncoderISR, RISING);
  attachInterrupt(digitalPinToInterrupt(ENC_R_A), rightEncoderISR, RISING);

  Serial.println("<STM_READY>");
}

void leftEncoderISR() {
  left_ticks += (digitalRead(ENC_L_B) ? -1 : 1);
}

void rightEncoderISR() {
  right_ticks += (digitalRead(ENC_R_B) ? -1 : 1);
}

float wheel_base = 0.227;   // meters (example)
float max_pwm = 255;

void setMotor(int dir_pin, int pwm_pin, float value) {
  if (value > 0) {
    digitalWrite(dir_pin, HIGH);
    analogWrite(pwm_pin, min(value, max_pwm));
  } else if (value < 0){
    digitalWrite(dir_pin, LOW);
    analogWrite(pwm_pin, min(-value, max_pwm));
  }
  else {
    digitalWrite(dir_pin, LOW);
    analogWrite(pwm_pin, 0);
  }
}

String rx = "";

void loop() {
  // ---- Serial receive ----
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      processCommand(rx);
      rx = "";
    } else {
      rx += c;
    }
  }

  // ---- PID loop ----
  if (millis() - last_pid_time >= PID_DT_MS) {
    computeWheelVelocity();
    updatePID();
    last_pid_time = millis();
  }

  // ---- Encoder feedback ----
  static unsigned long last_pub = 0;
  if (millis() - last_pub > 20) {
    Serial.print("<ENC,");
    Serial.print(left_ticks);
    Serial.print(",");
    Serial.print(right_ticks);
    Serial.println(">");
    last_pub = millis();
  }
}

void computeWheelVelocity() {
  long dl = left_ticks - prev_left_ticks;
  long dr = right_ticks - prev_right_ticks;

  prev_left_ticks = left_ticks;
  prev_right_ticks = right_ticks;

  float dt = PID_DT_MS / 1000.0;

  // ticks → radians → m/s
  v_left_meas =
    (dl * 2.0 * PI / TPR_LEFT) * WHEEL_RADIUS / dt;

  v_right_meas =
    (dr * 2.0 * PI / TPR_RIGHT) * WHEEL_RADIUS / dt;
}

void updatePID() {
  // --- Errors ---
  err_l = v_left_target - v_left_meas;
  err_r = v_right_target - v_right_meas;

  // --- Integrator ---
  sum_l += err_l * (PID_DT_MS / 1000.0);
  sum_r += err_r * (PID_DT_MS / 1000.0);

  // Anti-windup
  sum_l = constrain(sum_l, -1.0, 1.0);
  sum_r = constrain(sum_r, -1.0, 1.0);

  // --- PID output ---
  pwm_l += Kp * err_l + Ki * sum_l + Kd * (err_l - last_err_l);
  pwm_r += Kp * err_r + Ki * sum_r + Kd * (err_r - last_err_r);

  pwm_l = constrain(pwm_l, -PWM_LIMIT, PWM_LIMIT);
  pwm_r = constrain(pwm_r, -PWM_LIMIT, PWM_LIMIT);

  setMotor(DIR1, PWM1, pwm_l);
  setMotor(DIR2, PWM2, pwm_r);

  last_err_l = err_l;
  last_err_r = err_r;
}

void processCommand(String cmd) {
  if (cmd.startsWith("Reset")){
    left_ticks = 0;
    right_ticks = 0;

    prev_left_ticks = 0;
    prev_right_ticks = 0;

    return;
  }
  if (!cmd.startsWith("<VEL")) return;

  int i1 = cmd.indexOf(',');
  int i2 = cmd.indexOf(',', i1 + 1);
  int i3 = cmd.indexOf('>');

  if (i1 < 0 || i2 < 0 || i3 < 0) {
    Serial.println("Bad frame");
    return;
  }

  float v = cmd.substring(i1 + 1, i2).toFloat();
  float w = cmd.substring(i2 + 1, i3).toFloat();

  Serial.print("v=");
  Serial.print(v);
  Serial.print(" w=");
  Serial.println(w);

  v_left_target = v - (w * wheel_base / 2.0);
  v_right_target = v + (w * wheel_base / 2.0);
}


