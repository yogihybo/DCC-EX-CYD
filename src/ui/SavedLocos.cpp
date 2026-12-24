#include "SavedLocos.h"
#include <ArduinoJson.h>
#include <FileSystems.h>
#include <Settings.h>
#include <StreamUtils.h>

static String pathOf(uint16_t address) { return "/locos/" + String(address) + ".json"; }

static bool load(DynamicJsonDocument& doc, const String& path) {
    fs::FS& fs = Settings.getFS();
    for (size_t capacity = 1024; capacity <= 32768; capacity *= 2) {
        File file = fs.open(path);
        if (!file) return false;
        doc = DynamicJsonDocument(capacity);
        if (doc.capacity() == 0) return false; // out of memory
        ReadBufferingStream buffered(file, 64);
        DeserializationError error = deserializeJson(doc, buffered);
        file.close();
        if (error != DeserializationError::NoMemory) return !error;
    }
    return false;
}

// Written beside the old file first, so a failure can't lose it
static bool store(const JsonDocument& doc, const String& path) {
    static const char* TEMP = "/saving.tmp";
    fs::FS& fs = Settings.getFS();
    File file = fs.open(TEMP, "w");
    if (!file) return false;
    const size_t expected = measureJson(doc);
    const size_t written = serializeJson(doc, file);
    file.close();
    if (written != expected) { fs.remove(TEMP); return false; }
    if (fs.exists(path)) fs.remove(path); // SD cards won't rename over a file
    return fs.rename(TEMP, path);
}

bool SavedLocos::exists(uint16_t address) { return Settings.getFS().exists(pathOf(address)); }

String SavedLocos::name(uint16_t address) {
    if (!exists(address)) return "";
    File file = Settings.getFS().open(pathOf(address));
    StaticJsonDocument<16> filter;
    filter["name"] = true;
    StaticJsonDocument<192> doc;
    ReadBufferingStream buffered(file, 64);
    deserializeJson(doc, buffered, DeserializationOption::Filter(filter));
    file.close();
    return String(doc["name"] | "");
}

bool SavedLocos::save(uint16_t address, const char* name) {
    fs::FS& fs = Settings.getFS();
    DynamicJsonDocument doc(256);
    if (exists(address)) {
        if (!load(doc, pathOf(address))) return false; // leave a file we can't read alone
        DynamicJsonDocument bigger(doc.memoryUsage() + 128);
        if (!bigger.set(doc.as<JsonVariantConst>())) return false;
        doc = std::move(bigger);
    } else if (!fs.exists("/locos")) {
        fs.mkdir("/locos");
    }
    doc["name"] = name;
    return !doc.overflowed() && store(doc, pathOf(address));
}

bool SavedLocos::move(uint16_t from, uint16_t to) {
    fs::FS& fs = Settings.getFS();
    if (from == to || !exists(from) || exists(to)) return false;
    if (!fs.rename(pathOf(from), pathOf(to))) return false;

    DynamicJsonDocument groups(0);
    if (!fs.exists("/groups.json")) return true;
    if (!load(groups, "/groups.json")) return false;
    bool changed = false;
    for (JsonObject group : groups.as<JsonArray>())
        for (JsonVariant loco : group["locos"].as<JsonArray>())
            if (loco.as<int>() == from) { loco.set(to); changed = true; }
    return !changed || store(groups, "/groups.json");
}
