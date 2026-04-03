
#include "driver/spi_slave.h"
#include "driver/gpio.h"
#include <WiFi.h>
#include <WifiClient.h>
#include <ArduinoJson.h>
//Пины под SPI2 ESP32-C3
#define PIN_MISO 2
#define PIN_MOSI 7
#define PIN_SCLK 6
#define PIN_CS   10
//Буфер SPI
#define BUFFER_SIZE 8
//Данные от сети(надо сделать получение от стм)
const char* ssid="CityBOIIII";
const char* password = "D45sUrLP";
//Промежуточные
String linereader;
String ZoskiiParsinc;
DynamicJsonDocument doc(1024);
WiFiClient client;
float rawtemp;
float rawhumid;
//Итоговые
uint8_t temptosend;
uint16_t weatherid;
uint8_t humidtosend;

void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);
  delay(2000);
  //Настройка WIFI

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("ESPSHKA");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED)
  {
    delay(500);
    Serial.println("Connecting to WiFi..");
  }
  Serial.printf("Успешное подключение, IP: %s, Уровень сигнала: %d\n",WiFi.localIP().toString().c_str(),WiFi.RSSI());
  //Настройка SPI SLAVE
  spi_bus_config_t buscfg= {};
  buscfg.mosi_io_num=PIN_MOSI;
  buscfg.miso_io_num=PIN_MISO;
  buscfg.sclk_io_num=PIN_SCLK;
  buscfg.quadwp_io_num=-1;
  buscfg.quadhd_io_num=-1;

  spi_slave_interface_config_t slvcfg = {};
  slvcfg.mode=0;
  slvcfg.spics_io_num=PIN_CS;
  slvcfg.queue_size=1;
  slvcfg.flags=0;

  spi_slave_initialize(SPI2_HOST,&buscfg,&slvcfg,SPI_DMA_CH_AUTO);
}

void loop() {
  // put your main code here, to run repeatedly:

  uint8_t rx_buf[BUFFER_SIZE]={0};
  uint8_t tx_buf[BUFFER_SIZE]={0};

  spi_slave_transaction_t t={};
  t.length=BUFFER_SIZE*8;
  t.tx_buffer=tx_buf;
  t.rx_buffer=rx_buf;
//Ждем ответа от stm
  while (rx_buf[0]==0)
  {
    spi_slave_transmit(SPI2_HOST,&t,portMAX_DELAY); //Получаем команду на rx_buf[0]
    delay(1000);
  }
  if (rx_buf[0]==0x67) {
     rawtemp = temperatureRead();
     temptosend = (uint8_t)(rawtemp);
    }
  if (rx_buf[0]==0x61) {
     client.connect("api.openweathermap.org",80);
     client.println("GET /data/2.5/weather?q=Kazan,RU&appid=a2b6bc1f4e9ffcbfd4113e3457350af6 HTTP/1.1");
     client.println("Host: api.openweathermap.org");
     client.println("Connection: close");
     client.println();
     while (!client.available()){}
     while (client.available())
     {
      linereader = client.readStringUntil('\n');
      if(linereader=="\r")
      {
        while (client.available()){ZoskiiParsinc = client.readStringUntil('\n'); }
      }
     }
//parsim
    doc.clear();
    deserializeJson(doc,ZoskiiParsinc);
    rawtemp = doc["main"]["temp"];
    rawtemp = rawtemp - 273.15;
    humidtosend=doc["main"]["humidity"];
    weatherid = doc["weather"][0]["id"];
    temptosend=(uint8_t)(rawtemp);
    client.stop();
    }
  tx_buf[0]=temptosend;
  tx_buf[1]=(uint8_t)(weatherid >> 8);
  tx_buf[2]=(uint8_t)(weatherid & 0xFF);
  tx_buf[3]=humidtosend;
  spi_slave_transmit(SPI2_HOST,&t,portMAX_DELAY);
}
