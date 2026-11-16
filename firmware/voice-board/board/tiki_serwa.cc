#include "tiki_serwa.h"

#include "mcp_server.h"

#include <cJSON.h>
#include <driver/ledc.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include <algorithm>
#include <cstring>

#define TAG "TikiSerwa"

namespace tiki_serwa {
namespace {

constexpr int MAKS = 5;
constexpr ledc_timer_t ZEGAR = LEDC_TIMER_1;
constexpr ledc_mode_t TRYB = LEDC_LOW_SPEED_MODE;
constexpr int KANAL0 = 2;                 // kanały 2..6 (0 i 1 zostają wolne)
constexpr int ROZDZIELCZOSC = 14;         // bitów
constexpr int OKRES_US = 20000;           // 50 Hz
constexpr int IMPULS_MIN_US = 500;        // 0 stopni
constexpr int IMPULS_MAX_US = 2500;       // 180 stopni
constexpr int PUSC_PO_MS = 1200;          // po tylu ms bez ruchu serwo puszcza

int ile_ = 0;
gpio_num_t piny_[MAKS];
esp_timer_handle_t pusc_[MAKS] = {};

struct Zadanie { int typ; int port; int razy; };   // typ 0 = machnij, 1 = test
QueueHandle_t kolejka_ = nullptr;

ledc_channel_t Kanal(int i) { return static_cast<ledc_channel_t>(KANAL0 + i); }

void Pusc(void* arg) {
    const int i = reinterpret_cast<intptr_t>(arg);
    ledc_set_duty(TRYB, Kanal(i), 0);
    ledc_update_duty(TRYB, Kanal(i));
}

void Praca(void*) {
    Zadanie z;
    while (true) {
        if (xQueueReceive(kolejka_, &z, portMAX_DELAY) != pdTRUE) continue;
        const int od = z.typ == 1 ? 1 : z.port;
        const int doo = z.typ == 1 ? ile_ : z.port;
        for (int p = od; p <= doo; p++) {
            const int razy = z.typ == 1 ? p : z.razy;
            if (z.typ == 1) ESP_LOGI(TAG, "test: port %d (GPIO%d) macha %d razy", p, piny_[p - 1], razy);
            for (int k = 0; k < razy; k++) {
                Ustaw(p, 60);
                vTaskDelay(pdMS_TO_TICKS(350));
                Ustaw(p, 120);
                vTaskDelay(pdMS_TO_TICKS(350));
            }
            Ustaw(p, 90);
            if (z.typ == 1) vTaskDelay(pdMS_TO_TICKS(1500));
        }
    }
}

}  // namespace

void Start(const gpio_num_t* piny, int ile) {
    ile_ = std::min(ile, MAKS);
    ledc_timer_config_t t = {};
    t.speed_mode = TRYB;
    t.duty_resolution = static_cast<ledc_timer_bit_t>(ROZDZIELCZOSC);
    t.timer_num = ZEGAR;
    t.freq_hz = 1000000 / OKRES_US;
    t.clk_cfg = LEDC_AUTO_CLK;
    if (ledc_timer_config(&t) != ESP_OK) {
        ESP_LOGE(TAG, "LEDC: brak zegara");
        ile_ = 0;
        return;
    }
    for (int i = 0; i < ile_; i++) {
        piny_[i] = piny[i];
        ledc_channel_config_t c = {};
        c.gpio_num = piny[i];
        c.speed_mode = TRYB;
        c.channel = Kanal(i);
        c.timer_sel = ZEGAR;
        c.duty = 0;   // bez impulsów: serwo stoi luźno, dopóki ktoś nie każe się ruszyć
        ledc_channel_config(&c);
        esp_timer_create_args_t a = {};
        a.callback = Pusc;
        a.arg = reinterpret_cast<void*>(static_cast<intptr_t>(i));
        a.dispatch_method = ESP_TIMER_TASK;
        a.name = "serwo_pusc";
        esp_timer_create(&a, &pusc_[i]);
        ESP_LOGI(TAG, "port %d = GPIO%d", i + 1, piny[i]);
    }
    kolejka_ = xQueueCreate(4, sizeof(Zadanie));
    xTaskCreate(Praca, "tiki_serwa", 3072, nullptr, 2, nullptr);
}

bool Ustaw(int port, int kat) {
    if (port < 1 || port > ile_) return false;
    const int i = port - 1;
    kat = std::clamp(kat, 0, 180);
    const int us = IMPULS_MIN_US + (IMPULS_MAX_US - IMPULS_MIN_US) * kat / 180;
    const uint32_t duty = static_cast<uint32_t>(((1 << ROZDZIELCZOSC) - 1) * static_cast<int64_t>(us) / OKRES_US);
    ledc_set_duty(TRYB, Kanal(i), duty);
    ledc_update_duty(TRYB, Kanal(i));
    esp_timer_stop(pusc_[i]);
    esp_timer_start_once(pusc_[i], PUSC_PO_MS * 1000LL);
    return true;
}

bool Machnij(int port, int razy) {
    if (port < 1 || port > ile_ || !kolejka_) return false;
    Zadanie z = {0, port, std::clamp(razy, 1, 10)};
    return xQueueSend(kolejka_, &z, 0) == pdTRUE;
}

void Test() {
    if (!kolejka_) return;
    Zadanie z = {1, 0, 0};
    xQueueSend(kolejka_, &z, 0);
}

void DodajNarzedzia() {
    if (ile_ == 0) return;
    auto& mcp = McpServer::GetInstance();
    mcp.AddTool("self.servo.set_angle",
        "Move a servo motor plugged into the device. Use only when the user asks to move a servo, motor, arm or lid. "
        "port: 1-5, angle: 0-180 degrees (90 = middle).",
        PropertyList({Property("port", kPropertyTypeInteger, 1, MAKS),
                      Property("angle", kPropertyTypeInteger, 0, 180)}),
        [](const PropertyList& p) -> ReturnValue {
            return Ustaw(p["port"].value<int>(), p["angle"].value<int>());
        });
    mcp.AddTool("self.servo.wiggle",
        "Wiggle a servo motor back and forth. Use only when the user asks. port: 1-5, times: 1-10.",
        PropertyList({Property("port", kPropertyTypeInteger, 1, MAKS),
                      Property("times", kPropertyTypeInteger, 2, 1, 10)}),
        [](const PropertyList& p) -> ReturnValue {
            return Machnij(p["port"].value<int>(), p["times"].value<int>());
        });
}

bool Polecenie(const char* json) {
    cJSON* j = cJSON_Parse(json);
    if (!j) return false;
    bool moje = false;
    const cJSON* t = cJSON_GetObjectItem(j, "t");
    if (cJSON_IsString(t)) {
        const cJSON* port = cJSON_GetObjectItem(j, "port");
        const int p = cJSON_IsNumber(port) ? port->valueint : 0;
        if (!strcmp(t->valuestring, "serwo")) {
            const cJSON* kat = cJSON_GetObjectItem(j, "kat");
            moje = true;
            ESP_LOGI(TAG, "z sieci: port %d -> %d st. %s", p, cJSON_IsNumber(kat) ? kat->valueint : -1,
                     Ustaw(p, cJSON_IsNumber(kat) ? kat->valueint : 90) ? "" : "(zły port)");
        } else if (!strcmp(t->valuestring, "machnij")) {
            const cJSON* razy = cJSON_GetObjectItem(j, "razy");
            moje = true;
            Machnij(p, cJSON_IsNumber(razy) ? razy->valueint : 2);
        } else if (!strcmp(t->valuestring, "serwo_test")) {
            moje = true;
            Test();
        }
    }
    cJSON_Delete(j);
    return moje;
}

}  // namespace tiki_serwa
