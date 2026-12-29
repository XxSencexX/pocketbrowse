#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClient.h>

// Keep real credentials in an untracked local config header in your own copy.
#ifndef WIFI_SSID
#define WIFI_SSID "CHANGE_ME"
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD "CHANGE_ME"
#endif

static constexpr size_t URL_LIMIT = 192;
static constexpr size_t BODY_LIMIT = 8192;
static char requestLine[URL_LIMIT];
static size_t requestLength = 0;

static void sendLine(const String& line) {
  Serial.println(line);
}

static bool safeHttpUrl(const char* url) {
  return strncmp(url, "http://", 7) == 0 && strchr(url, '\r') == nullptr &&
         strchr(url, '\n') == nullptr && strchr(url, '@') == nullptr;
}

static void renderText(WiFiClient* stream, size_t limit) {
  bool inTag = false;
  bool pendingSpace = false;
  size_t readCount = 0;
  String line;
  line.reserve(120);

  while (stream->connected() && readCount < limit) {
    while (stream->available() && readCount < limit) {
      char c = (char)stream->read();
      readCount++;
      if (c == '<') {
        inTag = true;
        pendingSpace = true;
      } else if (c == '>') {
        inTag = false;
      } else if (!inTag && (c == '\n' || c == '\r')) {
        if (line.length()) {
          sendLine(line);
          line = "";
        }
      } else if (!inTag && (uint8_t)c >= 32 && (uint8_t)c < 127) {
        if (pendingSpace && line.length() && line.length() < 118) line += ' ';
        pendingSpace = false;
        if (c != ' ' || !line.endsWith(" ")) line += c;
        if (line.length() >= 120) {
          sendLine(line);
          line = "";
        }
      }
    }
    if (!stream->connected()) break;
    delay(1);
  }
  if (line.length()) sendLine(line);
  if (readCount >= limit) sendLine("[page truncated at 8 KiB]");
}

static void handleRequest(const char* url) {
  if (WiFi.status() != WL_CONNECTED) {
    sendLine("BEGIN 0");
    sendLine("Wi-Fi is not connected.");
    sendLine("END");
    return;
  }
  if (!safeHttpUrl(url)) {
    sendLine("BEGIN 400");
    sendLine("Only http:// URLs are supported.");
    sendLine("END");
    return;
  }

  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(String(url))) {
    sendLine("BEGIN 400");
    sendLine("Could not parse URL.");
    sendLine("END");
    return;
  }

  int status = http.GET();
  sendLine(String("BEGIN ") + status);
  if (status > 0) {
    WiFiClient* stream = http.getStreamPtr();
    renderText(stream, BODY_LIMIT);
  } else {
    sendLine("Request failed. Check Wi-Fi and the URL.");
  }
  http.end();
  sendLine("END");
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void loop() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      requestLine[requestLength] = '\0';
      if (requestLength) handleRequest(requestLine);
      requestLength = 0;
    } else if (requestLength + 1 < sizeof(requestLine) && (uint8_t)c >= 32) {
      requestLine[requestLength++] = c;
    } else if (requestLength + 1 >= sizeof(requestLine)) {
      requestLength = 0;
      sendLine("BEGIN 414");
      sendLine("URL is too long.");
      sendLine("END");
    }
  }
  delay(2);
}
