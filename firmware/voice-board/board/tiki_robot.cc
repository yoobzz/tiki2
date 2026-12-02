#include "tiki_robot.h"

#include "device_state.h"
#include "mcp_server.h"

#include <cJSON.h>
#include <driver/uart.h>
#include <esp_log.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#define TAG "TikiRobot"

namespace tiki_robot {
namespace {

constexpr uart_port_t PORT = UART_NUM_1;
bool ok_ = false;
int ostatni_stan_ = -1;

// kierunek z narzędzia -> (jazda, skręt) jako ułamek prędkości; skręt > 0 = w prawo
bool Kierunek(const std::string& k, float* v, float* s) {
    struct { const char* nazwa; float v, s; } tab[] = {
        {"forward", 1, 0}, {"back", -1, 0}, {"left", 0, -1}, {"right", 0, 1},
        {"forward_left", 1, -0.5f}, {"forward_right", 1, 0.5f},
        {"back_left", -1, -0.5f}, {"back_right", -1, 0.5f},
    };
    for (auto& t : tab) {
        if (k == t.nazwa) {
            *v = t.v;
            *s = t.s;
            return true;
        }
    }
    return false;
}

const char* Poza(const std::string& p) {
    if (p == "stand") return "stoj";
    if (p == "tall") return "wysoko";
    if (p == "crouch") return "kucnij";
    if (p == "dance") return "taniec";
    if (p == "bow") return "uklon";
    if (p == "park") return "parking";
    return nullptr;
}

}  // namespace

void Start(gpio_num_t tx, int baud) {
    uart_config_t c = {};
    c.baud_rate = baud;
    c.data_bits = UART_DATA_8_BITS;
    c.parity = UART_PARITY_DISABLE;
    c.stop_bits = UART_STOP_BITS_1;
    c.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    c.source_clk = UART_SCLK_DEFAULT;
    if (uart_driver_install(PORT, 256, 0, 0, nullptr, 0) != ESP_OK || uart_param_config(PORT, &c) != ESP_OK ||
        uart_set_pin(PORT, tx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) {
        ESP_LOGE(TAG, "UART%d na GPIO%d: nie wystartował", PORT, tx);
        return;
    }
    ok_ = true;
    ESP_LOGI(TAG, "robot: UART%d TX = GPIO%d, %d bodów", PORT, tx, baud);
}

void Wyslij(const char* linia) {
    if (!ok_ || !linia) return;
    uart_write_bytes(PORT, linia, strlen(linia));
    uart_write_bytes(PORT, "\n", 1);
    ESP_LOGI(TAG, "-> %s", linia);
}

void StanUrzadzenia(int stan) {
    if (!ok_ || stan == ostatni_stan_) return;
    ostatni_stan_ = stan;
    switch (stan) {
        case kDeviceStateListening:
            Wyslij("L sluch");
            break;
        case kDeviceStateSpeaking:
            Wyslij("L mowa");
            break;
        case kDeviceStateConnecting:
            Wyslij("L mysli");
            break;
        case kDeviceStateIdle:
            Wyslij("L stan");
            break;
        default:
            break;
    }
}

void Emocja(const char* emocja) {
    if (!ok_ || !emocja || !*emocja) return;
    char l[40];
    snprintf(l, sizeof(l), "E %.30s", emocja);
    Wyslij(l);
}

void DodajNarzedzia() {
    if (!ok_) return;
    auto& mcp = McpServer::GetInstance();
    mcp.AddTool("self.robot.drive",
        "Drive your own body: you are a small two-wheeled self-balancing robot with legs. Use when the user asks you to "
        "move, come closer, go away, turn around or drive. direction: forward, back, left, right (turn on the spot), "
        "forward_left, forward_right, back_left, back_right. seconds: 0.5-8. speed: 10-100 percent (start with 40).",
        PropertyList({Property("direction", kPropertyTypeString),
                      Property("seconds", kPropertyTypeInteger, 2, 1, 8),
                      Property("speed", kPropertyTypeInteger, 40, 10, 100)}),
        [](const PropertyList& p) -> ReturnValue {
            float v, s;
            if (!Kierunek(p["direction"].value<std::string>(), &v, &s)) return false;
            const int predkosc = p["speed"].value<int>();
            char l[40];
            snprintf(l, sizeof(l), "J %d %d %d", (int)(v * predkosc), (int)(s * predkosc), p["seconds"].value<int>() * 1000);
            Wyslij(l);
            return true;
        });
    mcp.AddTool("self.robot.pose",
        "Move your legs. pose: stand (normal), tall (legs straight), crouch (low), dance (sway for a few seconds), "
        "bow (short bow), park (fold legs before being picked up).",
        PropertyList({Property("pose", kPropertyTypeString)}),
        [](const PropertyList& p) -> ReturnValue {
            const char* n = Poza(p["pose"].value<std::string>());
            if (!n) return false;
            char l[24];
            snprintf(l, sizeof(l), "P %s", n);
            Wyslij(l);
            return true;
        });
    mcp.AddTool("self.robot.lights",
        "Set the light strip on your body. mode: status (default, shows balance state), off, rainbow, color. "
        "For color give red, green, blue 0-255.",
        PropertyList({Property("mode", kPropertyTypeString),
                      Property("red", kPropertyTypeInteger, 0, 0, 255),
                      Property("green", kPropertyTypeInteger, 120, 0, 255),
                      Property("blue", kPropertyTypeInteger, 255, 0, 255)}),
        [](const PropertyList& p) -> ReturnValue {
            const std::string m = p["mode"].value<std::string>();
            char l[40];
            if (m == "color") {
                snprintf(l, sizeof(l), "L kolor %d %d %d", p["red"].value<int>(), p["green"].value<int>(), p["blue"].value<int>());
            } else if (m == "status" || m == "off" || m == "rainbow") {
                snprintf(l, sizeof(l), "L %s", m == "status" ? "stan" : (m == "off" ? "wyl" : "tecza"));
            } else {
                return false;
            }
            Wyslij(l);
            return true;
        });
    mcp.AddTool("self.robot.stop", "Stop driving immediately.", PropertyList(),
        [](const PropertyList&) -> ReturnValue {
            Wyslij("S");
            return true;
        });
}

bool Polecenie(const char* json) {
    cJSON* j = cJSON_Parse(json);
    if (!j) return false;
    bool moje = false;
    const cJSON* t = cJSON_GetObjectItem(j, "t");
    const cJSON* c = cJSON_GetObjectItem(j, "c");
    if (cJSON_IsString(t) && !strcmp(t->valuestring, "robot") && cJSON_IsString(c)) {
        moje = true;
        Wyslij(c->valuestring);
    }
    cJSON_Delete(j);
    return moje;
}

}  // namespace tiki_robot
