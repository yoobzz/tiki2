#include "tiki_muzyka.h"

#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>

#include <atomic>
#include <cstring>
#include <memory>

#include "application.h"
#include "mcp_server.h"
#include "protocols/protocol.h"

#define TAG "TikiMuzyka"

namespace tiki_muzyka {
namespace {

constexpr int CZESTOTLIWOSC = 24000;   // jak wyjście kodeka: bez przeliczania
constexpr int RAMKA_MS = 60;
constexpr int64_t GRA_US = 3 * 1000000LL;

std::atomic<int64_t> ostatnia_{0};
std::atomic<bool> wyciszona_{false};
std::atomic<uint32_t> ramek_{0}, pominietych_{0};

bool MaAdres() {
    esp_netif_t* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip = {};
    return netif && esp_netif_get_ip_info(netif, &ip) == ESP_OK && ip.ip.addr != 0;
}

void Odbior(void* arg) {
    const int port = reinterpret_cast<intptr_t>(arg);
    int gniazdo = -1;
    static uint8_t bufor[1500];
    bool gralo = false;
    while (true) {
        if (gniazdo < 0) {
            if (!MaAdres()) {
                vTaskDelay(pdMS_TO_TICKS(1000));
                continue;
            }
            gniazdo = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            sockaddr_in tu = {};
            tu.sin_family = AF_INET;
            tu.sin_port = htons(port);
            tu.sin_addr.s_addr = htonl(INADDR_ANY);
            timeval czas = {1, 0};
            if (gniazdo >= 0) setsockopt(gniazdo, SOL_SOCKET, SO_RCVTIMEO, &czas, sizeof(czas));
            if (gniazdo < 0 || bind(gniazdo, reinterpret_cast<sockaddr*>(&tu), sizeof(tu)) < 0) {
                ESP_LOGW(TAG, "port muzyki %d niedostępny", port);
                if (gniazdo >= 0) close(gniazdo);
                gniazdo = -1;
                vTaskDelay(pdMS_TO_TICKS(5000));
                continue;
            }
            ESP_LOGI(TAG, "muzyka na UDP %d", port);
        }
        const int n = recv(gniazdo, bufor, sizeof(bufor), 0);
        if (n <= 0) {
            if (gralo && esp_timer_get_time() - ostatnia_.load() > GRA_US) {
                ESP_LOGI(TAG, "cisza: %lu ramek, %lu pominiętych", (unsigned long)ramek_.load(),
                         (unsigned long)pominietych_.load());
                gralo = false;
            }
            if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
                close(gniazdo);
                gniazdo = -1;
            }
            continue;
        }
        ostatnia_.store(esp_timer_get_time());
        if (!gralo) {
            ESP_LOGI(TAG, "gra muzyka");
            gralo = true;
        }
        auto& app = Application::GetInstance();
        // w rozmowie (słucha, myśli, mówi) i przy wyciszeniu ramki przepadają: muzyka milknie
        if (wyciszona_.load() || app.GetDeviceState() != kDeviceStateIdle) {
            pominietych_++;
            continue;
        }
        auto pakiet = std::make_unique<AudioStreamPacket>();
        pakiet->sample_rate = CZESTOTLIWOSC;
        pakiet->frame_duration = RAMKA_MS;
        pakiet->payload.assign(bufor, bufor + n);
        if (app.GetAudioService().PushPacketToDecodeQueue(std::move(pakiet), false)) {
            ramek_++;
        } else {
            pominietych_++;   // kolejka pełna: Mac wysłał za dużo naraz
        }
    }
}

}  // namespace

void Start(int port) {
    xTaskCreate(Odbior, "tiki_muzyka", 4096, reinterpret_cast<void*>(static_cast<intptr_t>(port)), 4, nullptr);
}

bool Gra() { return esp_timer_get_time() - ostatnia_.load() < GRA_US; }

void DodajNarzedzia() {
    auto& mcp = McpServer::GetInstance();
    mcp.AddTool("self.spotify.get_state",
        "Music on Tiki comes from the user's own Spotify: in the Spotify app they choose the speaker 'Tiki'. "
        "Returns whether Spotify music is reaching Tiki right now and whether it is muted on Tiki. If the user "
        "asks to play music, do NOT play any other music: tell them to pick 'Tiki' as the speaker in the Spotify "
        "app (songs, pause and skipping are chosen there).",
        PropertyList(), [](const PropertyList&) -> ReturnValue {
            char b[120];
            snprintf(b, sizeof(b), "{\"spotify_playing\":%s,\"muted_on_tiki\":%s}", Gra() ? "true" : "false",
                     wyciszona_.load() ? "true" : "false");
            return std::string(b);
        });
    mcp.AddTool("self.spotify.set_muted",
        "Mute or unmute the Spotify music on Tiki (e.g. 'wycisz muzykę', 'włącz muzykę z powrotem'). "
        "Spotify keeps playing in the app; Tiki just stops or resumes the sound.",
        PropertyList({Property("muted", kPropertyTypeBoolean)}), [](const PropertyList& p) -> ReturnValue {
            wyciszona_.store(p["muted"].value<bool>());
            return true;
        });
}

}  // namespace tiki_muzyka
