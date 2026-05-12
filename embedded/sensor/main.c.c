#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "mqtt_client.h"

#define SENSOR_PIN GPIO_NUM_18 // IR vevő (pl. TSOP)
#define HIT_LED    GPIO_NUM_6

static const char *TAG = "Receiver";
static QueueHandle_t hit_queue;
static esp_mqtt_client_handle_t client;

typedef struct {
    int health;
} player_t;

player_t me = { .health = 100 };

// Megszakítás: ha az IR vevő jelet kap (általában alacsony szintre vált)
static void IRAM_ATTR hit_isr(void* arg) {
    int hit_signal = 1;
    xQueueSendFromISR(hit_queue, &hit_signal, NULL);
}

void hit_logic_task(void *params) {
    int hit;
    while (true) {
        if (xQueueReceive(hit_queue, &hit, portMAX_DELAY)) {
            me.health -= 10;
            ESP_LOGW(TAG, "TALÁLAT! Maradék élet: %d", me.health);

            // MQTT jelentés a sérülésről
            char msg[32];
            sprintf(msg, "p2_serult_hp_%d", me.health);
            esp_mqtt_client_publish(client, "lezer/allapot", msg, 0, 1, 0);

            // LED villogtatás (Tanári stílusú visszajelzés)
            for(int i=0; i<5; i++) {
                gpio_set_level(HIT_LED, 1);
                vTaskDelay(pdMS_TO_TICKS(100));
                gpio_set_level(HIT_LED, 0);
                vTaskDelay(pdMS_TO_TICKS(100));
            }
        }
    }
}

void app_main(void) {
    hit_queue = xQueueCreate(10, sizeof(int));
    
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << SENSOR_PIN),
        .mode = GPIO_MODE_INPUT,
        .intr_type = GPIO_INTR_NEGEDGE // A TSOP vevők alapból HIGH, jelre LOW lesz
    };
    gpio_config(&io_conf);
    gpio_set_direction(HIT_LED, GPIO_MODE_OUTPUT);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(SENSOR_PIN, hit_isr, NULL);

    esp_mqtt_client_config_t mqtt_cfg = { .broker.address.uri = "mqtt://petermqtt.local" };
    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_start(client);

    xTaskCreate(hit_logic_task, "HitLogic", 4096, NULL, 5, NULL);
}