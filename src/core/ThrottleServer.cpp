#include <ThrottleServer.h>
#include <AsyncTCP.h>
#include <AsyncJson.h>
#include <FileSystems.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <StreamUtils.h>
#include <Settings.h>
#include <Version.h>
#include "ui/LVGL_Layouts.h"
#include "ui/SettingsUI.h"
#include "ui/AboutUI.h"

extern volatile bool csIsConnected;

class WebLoggerHandler : public AsyncWebHandler {
public:
  WebLoggerHandler() {}
  virtual ~WebLoggerHandler() {}

  bool canHandle(AsyncWebServerRequest *request) const override {
    Serial.printf("[Web] Incoming: %s %s (Free Heap: %u)\n", request->methodToString(), request->url().c_str(), ESP.getFreeHeap());
    return false;
  }

  void handleRequest(AsyncWebServerRequest *request) override {}
};

ThrottleServer::ThrottleServer() : AsyncWebServer(80) { }

// The web pages may only read or change anything while Throttle Programming is
// open on the device. That is also when the touch UI has been freed, so there is
// enough heap to serve them.
static bool editingAllowed() { return SettingsUI::throttleProgrammingActive; }

// Files the web pages may use: /groups.json, and .json files directly inside
// /locos, /fns or /consists. The built-in function sets are served as static files.
static bool isDataFile(const String& url) {
  if (url == "/groups.json") return true;
  if (!url.endsWith(".json") || url.startsWith("/fns/builtin-")) return false;

  int start = url.startsWith("/locos/") ? 7 : url.startsWith("/fns/") ? 5 : url.startsWith("/consists/") ? 10 : 0;
  int end = url.length() - 5;
  if (!start || end <= start || end - start > 24) return false;
  for (int i = start; i < end; i++) {
    char c = url[i];
    if (!isalnum((unsigned char)c) && c != '-' && c != '_') return false;
  }
  return true;
}

static bool isList(const String& url) {
  return url == "/locos" || url == "/fns" || url == "/consists";
}

class ThrottleAPIHandler : public AsyncWebHandler {
  // Uploads go to a temporary file first and only replace the real one once every
  // byte is known to be stored, so a failed save never damages existing data.
  static constexpr const char* UPLOAD_PATH = "/upload.tmp";
  static constexpr size_t UPLOAD_MAX = 32768;

  AsyncWebServerRequest* _uploader = nullptr;  // one upload at a time
  int _uploadStatus = 0;                       // reply for _uploader, 0 = unfinished

public:
  ThrottleAPIHandler() {}
  virtual ~ThrottleAPIHandler() {}

  bool canHandle(AsyncWebServerRequest *request) const override {
    const String& url = request->url();
    switch (request->method()) {
      case HTTP_GET:    return isList(url) || isDataFile(url);
      case HTTP_PUT:
      case HTTP_DELETE: return isDataFile(url);
      default:          return false;
    }
  }

  void handleRequest(AsyncWebServerRequest *request) override {
    if (!editingAllowed()) {
      if (_uploader == request) _uploader = nullptr;
      request->send(403);
      return;
    }

    const String& url = request->url();
    if (request->method() == HTTP_PUT) {
      if (_uploader == request) {
        _uploader = nullptr;
        request->send(_uploadStatus ? _uploadStatus : 400);
      } else {
        request->send(request->contentLength() ? 503 : 400);
      }
    } else if (request->method() == HTTP_DELETE) {
      bool removed = false;
      if (xSemaphoreTake(lvgl_mutex, portMAX_DELAY) == pdTRUE) {
        fs::FS& fs = Settings.getFS();
        removed = fs.exists(url) && fs.remove(url);
        xSemaphoreGive(lvgl_mutex);
      }
      request->send(removed ? 204 : 404);
    } else if (isList(url)) {
      sendList(request, url);
    } else {
      sendFile(request, url);
    }
  }

  void handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) override {
    if (request->method() != HTTP_PUT || !editingAllowed()) return;

    if (index == 0 && !_uploader) {
      _uploader = request;
      _uploadStatus = total > UPLOAD_MAX ? 413 : 0;
      request->onDisconnect([this, request]() {
        if (_uploader == request) _uploader = nullptr;
      });
    }
    if (_uploader != request || _uploadStatus) return;

    if (xSemaphoreTake(lvgl_mutex, portMAX_DELAY) != pdTRUE) return;
    fs::FS& fs = Settings.getFS();
    File& file = request->_tempFile;

    if (index == 0) file = fs.open(UPLOAD_PATH, "w", true);
    if (!file || file.write(data, len) != len) {
      if (file) file.close();
      fs.remove(UPLOAD_PATH);
      _uploadStatus = 507;
    } else if (index + len == total) {
      file.close();
      _uploadStatus = commitUpload(fs, request->url(), total) ? 204 : 507;
    }
    xSemaphoreGive(lvgl_mutex);
  }

private:
  static bool commitUpload(fs::FS& fs, const String& path, size_t size) {
    File check = fs.open(UPLOAD_PATH, "r");
    bool complete = check && check.size() == size;
    if (check) check.close();

    if (complete) {
      int slash = path.lastIndexOf('/');
      if (slash > 0) {
        String dir = path.substring(0, slash);
        if (!fs.exists(dir)) fs.mkdir(dir);
      }
      if (fs.rename(UPLOAD_PATH, path)) return true;
      // In case it can't rename over an existing file
      if (fs.exists(path) && fs.remove(path) && fs.rename(UPLOAD_PATH, path)) return true;
    }
    fs.remove(UPLOAD_PATH);
    return false;
  }

  // One entry per file: its name, plus which function set a loco uses ("custom"
  // when it has its own) or which addresses a consist contains. Written as it
  // goes, so the number of files isn't limited by a fixed-size JSON document.
  static void sendList(AsyncWebServerRequest* request, const String& url) {
    AsyncResponseStream* response = request->beginResponseStream("application/json");
    response->addHeader("Cache-Control", "no-store");
    response->print("[");

    StaticJsonDocument<96> filter;
    filter["name"] = true;
    if (url == "/locos")    filter["functions"] = true;
    if (url == "/consists") filter["members"] = true;

    if (xSemaphoreTake(lvgl_mutex, portMAX_DELAY) == pdTRUE) {
      File dir = Settings.getFS().open(url);
      if (dir && dir.isDirectory()) {
        DynamicJsonDocument doc(768);
        DynamicJsonDocument item(512);
        bool first = true;

        while (File file = dir.openNextFile()) {
          const String path = file.path();
          if (!file.isDirectory() && isDataFile(path)) {
            doc.clear();
            {
              ReadBufferingStream buffered(file, 128);
              // A loco's own function list may not fit. That's fine: only its
              // presence matters here.
              deserializeJson(doc, buffered, DeserializationOption::Filter(filter));
            }
            item.clear();
            item["file"] = path;
            if (url == "/locos") {
              if (doc["functions"].is<JsonArray>()) item["functions"] = "custom";
              else item["functions"] = String(doc["functions"] | "");
            } else if (url == "/consists") {
              JsonArray members = item.createNestedArray("members");
              for (JsonObjectConst m : doc["members"].as<JsonArrayConst>()) members.add(m["address"] | 0);
            }
            if (!doc.containsKey("name")) {  // it came after a long function list
              StaticJsonDocument<32> nameOnly;
              nameOnly["name"] = true;
              doc.clear();
              file.seek(0);
              ReadBufferingStream buffered(file, 128);
              deserializeJson(doc, buffered, DeserializationOption::Filter(nameOnly));
            }
            item["name"] = doc["name"] | "";

            if (!first) response->print(",");
            first = false;
            serializeJson(item, *response);
          }
          file.close();
          yield();
        }
        dir.close();
      }
      xSemaphoreGive(lvgl_mutex);
    }

    response->print("]");
    request->send(response);
  }

  static void sendFile(AsyncWebServerRequest* request, const String& url) {
    File file;
    if (xSemaphoreTake(lvgl_mutex, portMAX_DELAY) == pdTRUE) {
      fs::FS& fs = Settings.getFS();
      if (fs.exists(url)) file = fs.open(url, "r");
      xSemaphoreGive(lvgl_mutex);
    }
    if (!file) {
      request->send(404);
      return;
    }

    AsyncWebServerResponse* response = request->beginResponse("application/json", file.size(),
      [file](uint8_t* buffer, size_t maxLen, size_t index) mutable -> size_t {
        size_t bytesRead = 0;
        if (xSemaphoreTake(lvgl_mutex, portMAX_DELAY) == pdTRUE) {
          bytesRead = file.read(buffer, maxLen);
          xSemaphoreGive(lvgl_mutex);
        }
        return bytesRead;
      });
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
  }
};

static void sendPage(AsyncWebServerRequest* request) {
  AsyncWebServerResponse* response = request->beginResponse(WebsiteFS,
    String(editingAllowed() ? "/www/app.html" : "/www/off.html"), "text/html");
  response->addHeader("Cache-Control", "no-store");
  request->send(response);
}

void ThrottleServer::begin() {
  // Force browser to use sequential connections instead of parallel ones.
  // Without this, 4+ simultaneous large file downloads exhaust the lwIP
  // TCP buffer heap, causing a deadlock.
  DefaultHeaders::Instance().addHeader("Connection", "close");

  // Polled by the pages. 403 = editing is off, otherwise "1" or "0" for whether
  // the command station is connected.
  on("/status", HTTP_GET, [](AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response = request->beginResponse(
      editingAllowed() ? 200 : 403, "text/plain", csIsConnected ? "1" : "0");
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
  });

  on("/cs", HTTP_GET, [](AsyncWebServerRequest* request) {
    if (!editingAllowed()) { request->send(403); return; }

    AsyncJsonResponse* response = new AsyncJsonResponse(false, 1024);
    JsonVariant& cs = response->getRoot();

    cs["ssid"] = Settings.CS.SSID();
    // Never send the stored WiFi password back over HTTP. Expose only whether one
    // is set; the UI leaves the field blank and a blank on save keeps the existing.
    cs["has_password"] = Settings.CS.password().length() > 0;
    cs["server"] = Settings.CS.server();
    cs["port"] = Settings.CS.port();

    String version("v");
    version += T3_VERSION_NAME;
    cs["version"] = version;
    cs["free_ram"] = ESP.getFreeHeap() / 1024;
    cs["ip"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : WiFi.softAPIP().toString();

    // Filled in by loop(), which holds the mutex while it does
    JsonObject station = cs.createNestedObject("station");
    if (xSemaphoreTake(lvgl_mutex, portMAX_DELAY) == pdTRUE) {
      station["version"] = csInfo.version;
      station["board"]   = csInfo.board;
      station["shield"]  = csInfo.shield;
      station["build"]   = csInfo.build;
      xSemaphoreGive(lvgl_mutex);
    }

    response->addHeader("Cache-Control", "no-store");
    response->setLength();
    request->send(response);
  });

  addHandler(new AsyncCallbackJsonWebHandler("/cs", [](AsyncWebServerRequest* request, JsonVariant &json) {
    if (!editingAllowed()) { request->send(403); return; }

    const String ssid = json["ssid"] | "";
    const String server = json["server"] | "";
    const String password = json["password"] | "";
    const uint16_t port = json["port"] | (uint16_t)0;
    if (ssid.isEmpty() || ssid.length() > 32 || server.isEmpty() || server.length() > 32 ||
        password.length() > 63 || port == 0) {
      request->send(400);
      return;
    }

    Settings.CS.SSID(ssid);
    Settings.CS.server(server);
    Settings.CS.port(port);
    // Blank/absent password = keep the currently stored one (the UI never
    // receives it, so it can't echo it back). Only overwrite on a real value.
    if (password.length() > 0) Settings.CS.password(password);

    // Defer save: Settings.save() needs more stack than async_tcp provides. The
    // short delay lets the reply out before the WiFi connection changes.
    BaseType_t started = xTaskCreate([](void*) {
      vTaskDelay(pdMS_TO_TICKS(500));
      if (xSemaphoreTake(lvgl_mutex, portMAX_DELAY) == pdTRUE) {
        Settings.save();
        xSemaphoreGive(lvgl_mutex);
      }
      Settings.dispatchEvent(SettingsClass::Event::CS_CHANGE);
      vTaskDelete(NULL);
    }, "cs_save", 6144, nullptr, 1, nullptr);
    request->send(started == pdPASS ? 204 : 503);
  }));

  addHandler(new WebLoggerHandler());
  addHandler(new ThrottleAPIHandler());

  // "/" is the editor while Throttle Programming is open on the device, and
  // otherwise a small page saying how to open it.
  on("/", HTTP_GET, sendPage);
  on("/index.html", HTTP_GET, sendPage);  // old bookmarks

  // The font's address changes whenever it does. Everything else is small, and "no-store" means a
  // browser can't keep running old pages after the website is updated.
  serveStatic("/icons.woff2", WebsiteFS, "/www/icons.woff2").setCacheControl("max-age=31536000");
  serveStatic("/", WebsiteFS, "/www/").setCacheControl("no-store");

  AsyncWebServer::begin();
}
