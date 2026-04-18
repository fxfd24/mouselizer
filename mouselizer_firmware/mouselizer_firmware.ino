#include <WiFi.h>
#include <driver/i2s.h>

const char* ssid = "rew";
const char* password = "Afahal117";

#define I2S_WS 7
#define I2S_SD 10
#define I2S_SCK 6
#define SAMPLE_RATE 16000 // Оставляем низкую частоту для стабильности

WiFiServer server(80);

void setup_i2s() {
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 4,
    .dma_buf_len = 256, // Маленькие буферы меньше нагружают шину
    .use_apll = false
  };
  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SCK, .ws_io_num = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE, .data_in_num = I2S_SD
  };
  i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &pin_config);
}

void setup() {
  Serial.begin(115200);
  WiFi.setSleep(false); // Запрещаем Wi-Fi засыпать
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  
  Serial.println("\n[1] WiFi OK");
  setup_i2s(); // ВКЛЮЧАЕМ ОБРАТНО
  Serial.println("[2] I2S OK");
  server.begin();
}

void loop() {
  WiFiClient client = server.available();
  if (client) {
    Serial.println("[3] Client Connected!");
    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: audio/wav");
    client.println("Access-Control-Allow-Origin: *");
    client.println("Connection: close");
    client.println();

    // Минимальный WAV заголовок
    uint8_t header[44];
    uint32_t sr = SAMPLE_RATE;
    uint32_t br = sr * 2;
    memcpy(header, "RIFF\xFF\xFF\xFF\xFFWAVEfmt \x10\0\0\0\x01\0\x01\0", 24);
    memcpy(header + 24, &sr, 4);
    memcpy(header + 28, &br, 4);
    memcpy(header + 32, "\x02\0\x10\0data\xFF\xFF\xFF\xFF", 12);
    client.write(header, 44);

    int16_t samples[128]; // Читаем маленькими порциями
    size_t bytes_read;

    while (client.connected()) {
      if (i2s_read(I2S_NUM_0, &samples, sizeof(samples), &bytes_read, pdMS_TO_TICKS(5)) == ESP_OK) {
        if (bytes_read > 0) {
          if (client.write((const uint8_t*)samples, bytes_read) == 0) break;
        }
      }
      yield(); // Важно: отдаем время системе на работу Wi-Fi
    }
    client.stop();
    Serial.println("[4] Disconnected");
  }
}