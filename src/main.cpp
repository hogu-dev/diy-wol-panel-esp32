#include <Arduino.h>

#include "network.h"
#include "ui.h"

namespace {

String inputLine;

void printHelp() {
  Serial.println("Commands:");
  Serial.println("  ping   - serial round-trip test");
  Serial.println("  wifi   - connect to Wi-Fi");
  Serial.println("  status - print Wi-Fi status");
  Serial.println("  tcp <host> <port> - test a TCP connection");
  Serial.println("  help   - show this command list");
}

void handleTcpCommand(const String &command) {
  const int firstSpace = command.indexOf(' ');
  const int secondSpace = firstSpace < 0 ? -1 : command.indexOf(' ', firstSpace + 1);

  if (firstSpace < 0 || secondSpace < 0) {
    Serial.println("Usage: tcp <host> <port>");
    return;
  }

  const String host = command.substring(firstSpace + 1, secondSpace);
  const String portText = command.substring(secondSpace + 1);
  const int port = portText.toInt();

  if (host.length() == 0 || port <= 0 || port > 65535) {
    Serial.println("Usage: tcp <host> <port>");
    return;
  }

  Serial.print("Testing TCP ");
  Serial.print(host);
  Serial.print(":");
  Serial.println(port);

  const network::TcpCheckResult result = network::tcpCheckDetailed(host.c_str(), static_cast<uint16_t>(port));
  Serial.print("Result: ");
  Serial.println(network::tcpCheckStatusName(result.status));
  if (result.resolvedIp != INADDR_NONE) {
    Serial.print("Resolved IP: ");
    Serial.println(result.resolvedIp);
  }
  Serial.print("Elapsed: ");
  Serial.print(result.elapsedMs);
  Serial.println(" ms");
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println();
  Serial.println("ESP32 WoL Panel boot test");
  Serial.println("Board: Elecrow CrowPanel 5 / ESP32-S3-WROOM-1-N4R8");
  Serial.println("Phase: serial bring-up");
  Serial.printf("CPU frequency: %u MHz\n", ESP.getCpuFreqMHz());
  Serial.printf("Flash size: %u bytes\n", ESP.getFlashChipSize());
  Serial.printf("PSRAM size: %u bytes\n", ESP.getPsramSize());
  Serial.printf("Free PSRAM: %u bytes\n", ESP.getFreePsram());
  Serial.println("Starting touchscreen UI...");
  ui::begin();
  ui::startAutoConnect();
  printHelp();
}

void handleSerial() {
  while (Serial.available()) {
    const char c = static_cast<char>(Serial.read());

    if (c == '\r') {
      continue;
    }

    if (c != '\n') {
      inputLine += c;
      continue;
    }

    String command = inputLine;
    inputLine = "";
    command.trim();

    if (command.equalsIgnoreCase("ping")) {
      Serial.println("pong");
    } else if (command.equalsIgnoreCase("wifi")) {
      if (!network::hasCredentials()) {
        Serial.println("Missing Wi-Fi credentials. Copy include/secrets.example.h to include/secrets.h and edit it.");
        continue;
      }

      Serial.println("Connecting to Wi-Fi...");
      Serial.println(network::connect() ? "Wi-Fi connected." : "Wi-Fi connection failed.");
      network::printStatus(Serial);
    } else if (command.equalsIgnoreCase("status")) {
      network::printStatus(Serial);
    } else if (command.startsWith("tcp ") || command.startsWith("TCP ")) {
      handleTcpCommand(command);
    } else if (command.equalsIgnoreCase("help")) {
      printHelp();
    } else if (command.length() > 0) {
      Serial.print("Unknown command: ");
      Serial.println(command);
    }
  }

  delay(20);
}

void loop() {
  handleSerial();
  ui::loop();
}
