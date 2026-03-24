#include "esp_camera.h"
#include <WiFi.h>
#include <Wire.h>
#include <MPU6050_light.h>

// -------------------- WiFi --------------------
const char* ssid = "GlobeAtHome_6acd0";
const char* password = "U7CeJb4Z";

// -------------------- MPU6050 --------------------
MPU6050 mpu(Wire);
unsigned long timer = 0;
float prevTotal = 0;
float threshold = 0.15; 

// -------------------- Buzzer --------------------
#define BUZZER_PIN 13

// -------------------- Camera --------------------
#include "board_config.h"
void startCameraServer();
void setupLedFlash();

void setup() {
  Serial.begin(115200);
  Serial.setDebugOutput(true);
  Serial.println();

  // --------- Initialize MPU6050 ---------
  Wire.begin(14, 15); // SDA = GPIO14, SCL = GPIO15
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  Serial.println("Initializing MPU6050...");
  byte status = mpu.begin();
  Serial.print("MPU6050 status: ");
  Serial.println(status);

  if (status != 0) {
    Serial.println("❌ MPU6050 NOT CONNECTED!");
    while (1);
  }

  Serial.println("⚠️ Keep sensor still for calibration...");
  delay(3000);
  mpu.calcOffsets();  // calibration
  Serial.println("✅ Calibration done!");

  // --------- Initialize Camera ---------
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.frame_size = FRAMESIZE_UXGA;
  config.pixel_format = PIXFORMAT_JPEG;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.jpeg_quality = 12;
  config.fb_count = 1;

  if (config.pixel_format == PIXFORMAT_JPEG && psramFound()) {
    config.jpeg_quality = 10;
    config.fb_count = 2;
    config.grab_mode = CAMERA_GRAB_LATEST;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x\n", err);
    return;
  }

  sensor_t* s = esp_camera_sensor_get();
  if (s->id.PID == OV2640_PID) {
    s->set_vflip(s, 1);
    s->set_brightness(s, 1);
    s->set_saturation(s, -2);
    s->set_framesize(s, FRAMESIZE_QVGA);
  }

#if defined(LED_GPIO_NUM)
  setupLedFlash();
#endif

  WiFi.begin(ssid, password);
  WiFi.setSleep(false);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");

  startCameraServer();
  Serial.print("Camera Ready! Connect at http://");
  Serial.println(WiFi.localIP());
}

void loop() {
  mpu.update();

  if ((millis() - timer) > 200) {
    float ax = mpu.getAccX();
    float ay = mpu.getAccY();
    float az = mpu.getAccZ();

    float total = sqrt(ax*ax + ay*ay + az*az);
    total = 0.7 * prevTotal + 0.3 * total;
    float diff = abs(total - prevTotal);

    Serial.print("X: "); Serial.print(ax);
    Serial.print(" Y: "); Serial.print(ay);
    Serial.print(" Z: "); Serial.print(az);
    Serial.print(" | Motion: "); Serial.println(diff);

    if (diff > threshold && total > 0.1) {
        Serial.println("⚠️ TAMPER DETECTED!");
        tone(BUZZER_PIN, 2000);  // Buzzer ON
    } else {
        noTone(BUZZER_PIN);      // Buzzer OFF
    }

    prevTotal = total;
    timer = millis();
  }

  delay(50); // small delay to reduce CPU usage
}