#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h> // Required for Cloudflare HTTPS
#include "secrets.h" 

#define I2C_SDA 8
#define I2C_SCL 9

#define MPU_ADDR 0x68
#define AHT_ADDR 0x38
#define BMP_ADDR 0x77

// --- BMP280 ROM Variables ---
uint16_t dig_T1; int16_t  dig_T2, dig_T3;
uint16_t dig_P1; int16_t  dig_P2, dig_P3, dig_P4, dig_P5, dig_P6, dig_P7, dig_P8, dig_P9;
int32_t  t_fine;

uint16_t read16_LE(uint8_t reg) {
  Wire.beginTransmission(BMP_ADDR);
  Wire.write(reg);
  Wire.endTransmission();
  Wire.requestFrom(BMP_ADDR, 2);
  return (Wire.read() | (Wire.read() << 8));
}

void setup() {
  Serial.begin(115200);
  delay(3000); 

  Serial.println("\n--- Booting Digital Twin Edge Node v3.1 (Secure TLS Bypass) ---");

  // --- Wi-Fi Connect ---
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWi-Fi Connected! IP: " + WiFi.localIP().toString());

  // --- Hardware Init ---
  Wire.begin(I2C_SDA, I2C_SCL);
  delay(250); 

  Wire.beginTransmission(MPU_ADDR); Wire.write(0x6B); Wire.write(0x00); Wire.endTransmission();
  Wire.beginTransmission(AHT_ADDR); Wire.write(0xBE); Wire.write(0x08); Wire.write(0x00); Wire.endTransmission();
  delay(10);

  dig_T1 = read16_LE(0x88); dig_T2 = (int16_t)read16_LE(0x8A); dig_T3 = (int16_t)read16_LE(0x8C);
  dig_P1 = read16_LE(0x8E); dig_P2 = (int16_t)read16_LE(0x90); dig_P3 = (int16_t)read16_LE(0x92);
  dig_P4 = (int16_t)read16_LE(0x94); dig_P5 = (int16_t)read16_LE(0x96); dig_P6 = (int16_t)read16_LE(0x98);
  dig_P7 = (int16_t)read16_LE(0x9A); dig_P8 = (int16_t)read16_LE(0x9C); dig_P9 = (int16_t)read16_LE(0x9E);

  Wire.beginTransmission(BMP_ADDR); Wire.write(0xF4); Wire.write(0x27); Wire.endTransmission();
  Wire.beginTransmission(BMP_ADDR); Wire.write(0xF5); Wire.write(0xA0); Wire.endTransmission();

  Serial.println("System Ready. Transmitting to Cloudflare...\n");
}

void loop() {
  // 1. MPU6500 Read
  Wire.beginTransmission(MPU_ADDR); Wire.write(0x3B); Wire.endTransmission(false); 
  Wire.requestFrom((uint16_t)MPU_ADDR, (uint8_t)6, (uint8_t)true); 
  float gX = (int16_t)(Wire.read() << 8 | Wire.read()) / 16384.0;
  float gY = (int16_t)(Wire.read() << 8 | Wire.read()) / 16384.0;
  float gZ = (int16_t)(Wire.read() << 8 | Wire.read()) / 16384.0;

  // 2. AHT20 Read
  Wire.beginTransmission(AHT_ADDR); Wire.write(0xAC); Wire.write(0x33); Wire.write(0x00); Wire.endTransmission();
  delay(80); 
  Wire.requestFrom((uint16_t)AHT_ADDR, (uint8_t)6);
  uint8_t d[6]; for(int i=0; i<6; i++) d[i] = Wire.read();
  float humidity = ((((uint32_t)d[1] << 12) | ((uint32_t)d[2] << 4) | ((uint32_t)d[3] >> 4)) / 1048576.0f) * 100.0f;
  float env_temp = (((((uint32_t)(d[3] & 0x0F)) << 16) | ((uint32_t)d[4] << 8) | (uint32_t)d[5]) / 1048576.0f) * 200.0f - 50.0f;

  // 3. BMP280 Read
  Wire.beginTransmission(BMP_ADDR); Wire.write(0xF7); Wire.endTransmission(false); Wire.requestFrom((uint16_t)BMP_ADDR, (uint8_t)6);
  int32_t adc_P = (Wire.read() << 12) | (Wire.read() << 4) | (Wire.read() >> 4);
  int32_t adc_T = (Wire.read() << 12) | (Wire.read() << 4) | (Wire.read() >> 4);

  float var1 = (((float)adc_T)/16384.0 - ((float)dig_T1)/1024.0) * ((float)dig_T2);
  float var2 = ((((float)adc_T)/131072.0 - ((float)dig_T1)/8192.0) * (((float)adc_T)/131072.0 - ((float)dig_T1)/8192.0)) * ((float)dig_T3);
  t_fine = (int32_t)(var1 + var2);

  float p_var1, p_var2, p;
  p_var1 = ((float)t_fine/2.0) - 64000.0;
  p_var2 = p_var1 * p_var1 * ((float)dig_P6) / 32768.0;
  p_var2 = p_var2 + p_var1 * ((float)dig_P5) * 2.0;
  p_var2 = (p_var2/4.0)+(((float)dig_P4) * 65536.0);
  p_var1 = (((float)dig_P3) * p_var1 * p_var1 / 524288.0 + ((float)dig_P2) * p_var1) / 524288.0;
  p_var1 = (1.0 + p_var1 / 32768.0)*((float)dig_P1);
  if (p_var1 == 0.0) p = 0; 
  else {
    p = 1048576.0 - (float)adc_P;
    p = (p - (p_var2 / 4096.0)) * 6250.0 / p_var1;
    p_var1 = ((float)dig_P9) * p * p / 2147483648.0;
    p_var2 = p * ((float)dig_P8) / 32768.0;
    p = p + (p_var1 + p_var2 + ((float)dig_P7)) / 16.0;
  }
  float pressure_hPa = p / 100.0;

  // 4. JSON Format
  char jsonPayload[256];
  snprintf(jsonPayload, sizeof(jsonPayload),
           "{\"device_id\":\"S3_NODE_01\",\"vibration\":{\"x\":%.2f,\"y\":%.2f,\"z\":%.2f},\"environment\":{\"temperature\":%.2f,\"humidity\":%.2f,\"pressure\":%.2f}}",
           gX, gY, gZ, env_temp, humidity, pressure_hPa);

  // 5. Transmit
  if (WiFi.status() == WL_CONNECTED) {
    // SECURITY BYPASS: Accept Cloudflare's SSL Certificate automatically
    WiFiClientSecure client;
    client.setInsecure(); 

    HTTPClient http;
    http.begin(client, CLOUDFLARE_URL); 
    http.addHeader("Content-Type", "application/json");

    int httpResponseCode = http.POST(jsonPayload);

    Serial.println(jsonPayload);
    Serial.print("Oracle Server Response Code: ");
    Serial.println(httpResponseCode);
    Serial.println("-----------------------------------");

    http.end();
  } else {
    Serial.println("Wi-Fi Lost. Reconnecting...");
    WiFi.reconnect();
  }

  delay(500); 
}