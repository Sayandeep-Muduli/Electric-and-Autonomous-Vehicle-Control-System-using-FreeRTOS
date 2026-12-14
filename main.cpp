

#include <Arduino.h>
#include <Wire.h>
#include <DHT.h>
#include <ESP32Servo.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"


static constexpr int PIN_TRIG = 5;
static constexpr int PIN_ECHO = 18;
static constexpr int PIN_SERVO = 19;
static constexpr int PIN_OLED_SDA = 21;
static constexpr int PIN_OLED_SCL = 22;
static constexpr int PIN_BATTERY_ADC = 34;
static constexpr int PIN_THROTTLE_ADC = 35;
static constexpr int PIN_DHT = 4;
static constexpr int PIN_BRAKE_LED = 23;
static constexpr int PIN_AUTO_LED = 2;
static constexpr int PIN_BUZZER = 27;
static constexpr int PIN_ESTOP = 15;
static constexpr int PIN_MODE = 13;


static constexpr int PIN_MOTOR_PWM = 25;
static constexpr int PIN_MOTOR_IN1 = 26;
static constexpr int PIN_MOTOR_IN2 = 33;

static constexpr int DHT_TYPE = DHT22;
static constexpr int OLED_WIDTH = 128;
static constexpr int OLED_HEIGHT = 64;
static constexpr uint8_t OLED_ADDRESS = 0x3C;
static constexpr int MOTOR_PWM_CHANNEL = 0;
static constexpr int MOTOR_PWM_FREQ = 1000;
static constexpr int MOTOR_PWM_RESOLUTION = 8;

static constexpr EventBits_t BIT_OBSTACLE_DANGER = (1 << 0);
static constexpr EventBits_t BIT_BMS_ALERT = (1 << 1);
static constexpr EventBits_t BIT_ESTOP = (1 << 2);
static constexpr EventBits_t BIT_AUTO_MODE = (1 << 3);

DHT dht(PIN_DHT, DHT_TYPE);
Servo steeringServo;
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

QueueHandle_t distanceQueue = nullptr;
EventGroupHandle_t vehicleEvents = nullptr;
SemaphoreHandle_t displayMutex = nullptr;

volatile uint32_t lastEstopInterruptUs = 0;
volatile uint32_t lastModeInterruptUs = 0;
volatile bool autoModeEnabled = false;

float latestDistanceCm = 400.0f;
float latestBatteryVoltage = 48.0f;
float latestBatteryTempC = 25.0f;
float latestTargetSpeed = 0.0f;
float latestActualSpeed = 0.0f;
int latestPwm = 0;
bool oledReady = false;

void IRAM_ATTR estopISR() {
  const uint32_t now = micros();
  if (now - lastEstopInterruptUs > 30000) {
    lastEstopInterruptUs = now;
    BaseType_t higherPriorityTaskWoken = pdFALSE;
    if (vehicleEvents != nullptr) {
      xEventGroupSetBitsFromISR(vehicleEvents, BIT_ESTOP, &higherPriorityTaskWoken);
    }
    if (higherPriorityTaskWoken == pdTRUE) portYIELD_FROM_ISR();
  }
}

void IRAM_ATTR modeISR() {
  const uint32_t now = micros();
  if (now - lastModeInterruptUs > 300000) {
    lastModeInterruptUs = now;
    BaseType_t higherPriorityTaskWoken = pdFALSE;
    if (vehicleEvents != nullptr) {
      EventBits_t current = xEventGroupGetBitsFromISR(vehicleEvents);
      if (current & BIT_AUTO_MODE) {
        xEventGroupClearBitsFromISR(vehicleEvents, BIT_AUTO_MODE);
      } else {
        xEventGroupSetBitsFromISR(vehicleEvents, BIT_AUTO_MODE);
      }
    }
    if (higherPriorityTaskWoken == pdTRUE) portYIELD_FROM_ISR();
  }
}

float readDistanceCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  const unsigned long duration = pulseIn(PIN_ECHO, HIGH, 25000UL);
  if (duration == 0) return 400.0f;
  return (duration * 0.0343f) / 2.0f;
}

void obstacleTask(void *parameter) {
  (void)parameter;
  const TickType_t period = pdMS_TO_TICKS(50);
  TickType_t lastWake = xTaskGetTickCount();

  for (;;) {
    const float distance = readDistanceCm();
    latestDistanceCm = distance;
    xQueueOverwrite(distanceQueue, &distance);

    if (distance <= 25.0f) {
      xEventGroupSetBits(vehicleEvents, BIT_OBSTACLE_DANGER);
      digitalWrite(PIN_BRAKE_LED, HIGH);
      digitalWrite(PIN_BUZZER, HIGH);
    } else {
      xEventGroupClearBits(vehicleEvents, BIT_OBSTACLE_DANGER);
      digitalWrite(PIN_BRAKE_LED, LOW);
      digitalWrite(PIN_BUZZER, LOW);
    }
    vTaskDelayUntil(&lastWake, period);
  }
}

void batteryTask(void *parameter) {
  (void)parameter;
  const TickType_t period = pdMS_TO_TICKS(500);
  TickType_t lastWake = xTaskGetTickCount();

  for (;;) {
    const int raw = analogRead(PIN_BATTERY_ADC);
    latestBatteryVoltage = 36.0f + (raw / 4095.0f) * 18.0f;
    const float stateOfCharge = ((latestBatteryVoltage - 36.0f) / 18.0f) * 100.0f;
    const float temperature = dht.readTemperature();

    if (!isnan(temperature)) latestBatteryTempC = temperature;

    if (latestBatteryTempC > 45.0f || stateOfCharge < 20.0f) {
      xEventGroupSetBits(vehicleEvents, BIT_BMS_ALERT);
    } else {
      xEventGroupClearBits(vehicleEvents, BIT_BMS_ALERT);
    }
    vTaskDelayUntil(&lastWake, period);
  }
}

void modeStateTask(void *parameter) {
  (void)parameter;
  for (;;) {
    if (autoModeEnabled) xEventGroupSetBits(vehicleEvents, BIT_AUTO_MODE);
    else xEventGroupClearBits(vehicleEvents, BIT_AUTO_MODE);
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

void motorTask(void *parameter) {
  (void)parameter;
  const TickType_t period = pdMS_TO_TICKS(100);
  TickType_t lastWake = xTaskGetTickCount();

  for (;;) {
    const int rawThrottle = analogRead(PIN_THROTTLE_ADC);
    const float requestedSpeed = (rawThrottle / 4095.0f) * 100.0f;
    const EventBits_t flags = xEventGroupGetBits(vehicleEvents);

    float target = requestedSpeed;
    if (flags & (BIT_OBSTACLE_DANGER | BIT_ESTOP)) {
      target = 0.0f;
    } else if (flags & BIT_BMS_ALERT) {
      target = min(requestedSpeed, 25.0f);
    }

    // Simple rate-limited speed command for the demonstration.
    if (latestActualSpeed < target) latestActualSpeed = min(latestActualSpeed + 5.0f, target);
    else latestActualSpeed = max(latestActualSpeed - 8.0f, target);

    latestTargetSpeed = target;
    latestPwm = constrain((int)(latestActualSpeed * 255.0f / 100.0f), 0, 255);

    digitalWrite(PIN_MOTOR_IN1, HIGH);
    digitalWrite(PIN_MOTOR_IN2, LOW);
    ledcWrite(MOTOR_PWM_CHANNEL, latestPwm);

    const bool autoMode = (flags & BIT_AUTO_MODE) != 0;
    digitalWrite(PIN_AUTO_LED, autoMode ? HIGH : LOW);
    vTaskDelayUntil(&lastWake, period);
  }
}

void steeringTask(void *parameter) {
  (void)parameter;
  const TickType_t period = pdMS_TO_TICKS(100);
  TickType_t lastWake = xTaskGetTickCount();

  for (;;) {
    const EventBits_t flags = xEventGroupGetBits(vehicleEvents);
    int angle = 90;
    if ((flags & BIT_AUTO_MODE) && (flags & BIT_OBSTACLE_DANGER)) {
      angle = 125; // Illustrative evasive steering offset.
    }
    if (flags & BIT_ESTOP) angle = 90;
    steeringServo.write(angle);
    vTaskDelayUntil(&lastWake, period);
  }
}

void displayTask(void *parameter) {
  (void)parameter;
  const TickType_t period = pdMS_TO_TICKS(500);
  TickType_t lastWake = xTaskGetTickCount();

  for (;;) {
    if (oledReady && xSemaphoreTake(displayMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      const EventBits_t flags = xEventGroupGetBits(vehicleEvents);
      display.clearDisplay();
      display.setTextSize(1);
      display.setTextColor(SSD1306_WHITE);
      display.setCursor(0, 0);
      display.println("EV / ADAS CONTROLLER");
      display.printf("Distance: %.1f cm\n", latestDistanceCm);
      display.printf("Battery:  %.1f V\n", latestBatteryVoltage);
      display.printf("Temp:     %.1f C\n", latestBatteryTempC);
      display.printf("Speed:    %.1f km/h\n", latestActualSpeed);
      display.printf("PWM:      %d\n", latestPwm);
      if (flags & BIT_ESTOP) display.println("E-STOP ACTIVE");
      else if (flags & BIT_OBSTACLE_DANGER) display.println("OBSTACLE / BRAKE");
      else if (flags & BIT_BMS_ALERT) display.println("BMS ECO LIMIT");
      else display.println("SYSTEM NORMAL");
      display.display();
      xSemaphoreGive(displayMutex);
    }
    vTaskDelayUntil(&lastWake, period);
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);

  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BRAKE_LED, OUTPUT);
  pinMode(PIN_AUTO_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_ESTOP, INPUT_PULLUP);
  pinMode(PIN_MODE, INPUT_PULLUP);
  pinMode(PIN_MOTOR_IN1, OUTPUT);
  pinMode(PIN_MOTOR_IN2, OUTPUT);

  analogReadResolution(12);
  dht.begin();

  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  if (oledReady) {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.println("EV Controller Boot");
    display.display();
  }

  steeringServo.setPeriodHertz(50);
  steeringServo.attach(PIN_SERVO, 500, 2400);
  steeringServo.write(90);

  ledcSetup(MOTOR_PWM_CHANNEL, MOTOR_PWM_FREQ, MOTOR_PWM_RESOLUTION);
  ledcAttachPin(PIN_MOTOR_PWM, MOTOR_PWM_CHANNEL);
  ledcWrite(MOTOR_PWM_CHANNEL, 0);

  distanceQueue = xQueueCreate(1, sizeof(float));
  vehicleEvents = xEventGroupCreate();
  displayMutex = xSemaphoreCreateMutex();

  if (!distanceQueue || !vehicleEvents || !displayMutex) {
    Serial.println("ERROR: FreeRTOS object allocation failed.");
    while (true) delay(1000);
  }

  attachInterrupt(digitalPinToInterrupt(PIN_ESTOP), estopISR, FALLING);
  attachInterrupt(digitalPinToInterrupt(PIN_MODE), modeISR, FALLING);

  // Core 0: sensing and battery monitoring.
  xTaskCreatePinnedToCore(obstacleTask, "Obstacle", 4096, nullptr, 4, nullptr, 0);
  xTaskCreatePinnedToCore(batteryTask, "BMS", 4096, nullptr, 2, nullptr, 0);

  // Core 1: actuation and cockpit display.
  xTaskCreatePinnedToCore(steeringTask, "Steering", 3072, nullptr, 3, nullptr, 1);
  xTaskCreatePinnedToCore(motorTask, "Motor", 3072, nullptr, 3, nullptr, 1);
  xTaskCreatePinnedToCore(displayTask, "Display", 4096, nullptr, 1, nullptr, 1);
  xTaskCreatePinnedToCore(modeStateTask, "ModeState", 2048, nullptr, 1, nullptr, 1);

  Serial.println("FreeRTOS EV controller started.");
}

void loop() {
  // Work is performed by the pinned FreeRTOS tasks.
  vTaskDelay(pdMS_TO_TICKS(1000));
}
