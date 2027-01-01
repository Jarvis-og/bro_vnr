// ===== MOTOR PINS =====
#define L_PWM   PA8     // TIM1_CH1
#define L_IN1   PB12
#define L_IN2   PB13

#define R_PWM   PA9     // TIM1_CH2
#define R_IN1   PB14
#define R_IN2   PB15

#define LED PC13

// ===== ENCODER PINS =====
#define ENC_L   PA0
#define ENC_R   PA1

#define WHEEL_RADIUS   0.03f
#define WHEEL_BASE     0.14f
#define ENCODER_TPR    145.0f

#define CONTROL_HZ     100
#define DT             (1.0f / CONTROL_HZ)
#define TWO_PI         6.283185307f

float Kp = 15.0f;
float Ki = 3.0f;
float Kd = 0.0f;

volatile long enc_l = 0;
volatile long enc_r = 0;

float v_l_meas = 0, v_r_meas = 0;
float v_l_target = 0, v_r_target = 0;

float pwm_l = 0, pwm_r = 0;

float il = 0, ir = 0;

void setup() {
  pinMode(L_IN1, OUTPUT);
  pinMode(L_IN2, OUTPUT);
  pinMode(R_IN1, OUTPUT);
  pinMode(R_IN2, OUTPUT);
  pinMode(L_PWM, OUTPUT);
  pinMode(R_PWM, OUTPUT);
  pinMode(LED, OUTPUT);


  pinMode(ENC_L, INPUT_PULLUP);
  pinMode(ENC_R, INPUT_PULLUP);

  analogWriteFrequency(20000);  // 20 kHz PWM

  attachInterrupt(digitalPinToInterrupt(ENC_L), encLeftISR, RISING);
  attachInterrupt(digitalPinToInterrupt(ENC_R), encRightISR, RISING);

  Serial.begin(115200);
  delay(2000);
}

unsigned long lastControl = 0;
unsigned long lastFeedback = 0;

void loop() {
  parseSerial();

  while (1)
  {
    digitalWrite(LED, HIGH);
    delay (2000);
    digitalWrite(LED, LOW);
    delay (1000);
  }
  unsigned long now = millis();

  if (now - lastControl >= 10) {  // 100 Hz
    lastControl = now;

    computeVelocity();

    if (abs(v_l_target) < 0.001f) il = 0;
    if (abs(v_r_target) < 0.001f) ir = 0;
    
    pwm_l = pid(v_l_target, v_l_meas, il);
    pwm_r = pid(v_r_target, v_r_meas, ir);

    setMotor(L_PWM, L_IN1, L_IN2, pwm_l);
    setMotor(R_PWM, R_IN1, R_IN2, pwm_r);
  }

  if (now - lastFeedback >= 50) {  // 20 Hz
    lastFeedback = now;
    sendFeedback();
  }
}

void encLeftISR() {
  enc_l++;
}

void encRightISR() {
  enc_r++;
}

void setMotor(int pwmPin, int in1, int in2, float pwm) {
  pwm = constrain(pwm, -100, 100);

  if (abs(pwm) < 3.0f) {   // dead-zone
    digitalWrite(in1, LOW);
    digitalWrite(in2, LOW);
    analogWrite(pwmPin, 0);
    return;
  }

  if (pwm > 0) {
    digitalWrite(in1, HIGH);
    digitalWrite(in2, LOW);
  } else {
    digitalWrite(in1, LOW);
    digitalWrite(in2, HIGH);
    pwm = -pwm;
  }

  analogWrite(pwmPin, map(pwm, 0, 100, 0, 255));
}


float pid(float target, float measured, float &i_term) {
  float err = target - measured;
  i_term += err * DT;
  i_term = constrain(i_term, -50.0f, 50.0f);

  return Kp * err + Ki * i_term;
}

void computeVelocity() {
  
  noInterrupts(); //Interrupts zeroed
  long p_l = enc_l;
  long p_r = enc_r;
  enc_l = 0;
  enc_r = 0;
  interrupts(); //Interrupts record

  float omega_l = (TWO_PI * p_l) / (ENCODER_TPR * DT);
  float omega_r = (TWO_PI * p_r) / (ENCODER_TPR * DT);

  v_l_meas = omega_l * WHEEL_RADIUS;
  v_r_meas = omega_r * WHEEL_RADIUS;
}

void parseSerial() {
  if (!Serial.available()) return;

  String cmd = Serial.readStringUntil('\n');
  cmd.trim();

  if (cmd.startsWith("V")) {
    float v, w;
    sscanf(cmd.c_str(), "V %f %f", &v, &w);

    v_l_target = v - (w * WHEEL_BASE / 2.0f);
    v_r_target = v + (w * WHEEL_BASE / 2.0f);
  }
}

void sendFeedback() {
  Serial.print("HELLO");
  Serial.print("O ");
  Serial.print(v_l_meas, 3);
  Serial.print(" ");
  Serial.println(v_r_meas, 3);
}
