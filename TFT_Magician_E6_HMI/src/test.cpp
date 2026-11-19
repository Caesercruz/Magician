#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>

constexpr int ETH_SCK = 12, ETH_MISO = 13;
constexpr int ETH_MOSI = 11, ETH_CS = 6;
byte mac[] = {0x02, 0xE6, 0x00, 0x00, 0x00, 0x10};
IPAddress ip(192, 168, 5, 10), robot(192, 168, 5, 1);
IPAddress mask(255, 255, 255, 0), zero(0, 0, 0, 0);

void setup() {
Serial.begin(115200);
delay(1000);
pinMode(ETH_CS, OUTPUT);
digitalWrite(ETH_CS, HIGH);
SPI.begin(ETH_SCK, ETH_MISO, ETH_MOSI, ETH_CS);
Ethernet.init(ETH_CS);
Ethernet.begin(mac, ip, zero, zero, mask);
Ethernet.setRetransmissionTimeout(300);
Ethernet.setRetransmissionCount(1);
Serial.print("IP local: ");
Serial.println(Ethernet.localIP());
}

void loop() {
if (Ethernet.hardwareStatus() != EthernetW5500) {
Serial.println("W5500 nao detetado: verificar SPI/alimentacao.");
} else if (Ethernet.linkStatus() != LinkON) {
Serial.println("W5500 OK; sem ligacao Ethernet confirmada.");
} else {
EthernetClient client;
client.setConnectionTimeout(800);
if (client.connect(robot, 502)) {
Serial.println("W5500 OK; LINK OK; TCP 502 OK.");
} else {
Serial.println("LINK OK; falha ao abrir TCP 502.");
}
client.stop();
}
delay(3000);
}