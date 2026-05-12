#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "mqtt_client.h"

#define TRIGGER_PIN GPIO_NUM_4
#define IR_LED_PIN  GPIO_NUM_5 // Az infra LED lába

static const char *TAG = "Shooter";
static SemaphoreHandle_t shot_sem;
static esp_mqtt_client_handle_t client;

// Megszakítás a ravaszra (Tanári ISR stílus)
static void IRAM_ATTR trigger_isr(void* arg) {
    xSemaphoreGiveFromISR(shot_sem, NULL);
}

void shot_task(void *params) {
    while (true) {
        if (xSemaphoreTake(shot_sem, portMAX_DELAY)) {
            ESP_LOGI(TAG, "LÖVÉS!");
            
            // Fizikai IR jel küldése (itt most egy egyszerű villogtatás, 
            // de ide jöhet az IR protokoll kódja)
            gpio_set_level(IR_LED_PIN, 1);
            vTaskDelay(pdMS_TO_TICKS(100)); 
            gpio_set_level(IR_LED_PIN, 0);

            // MQTT jelentés a szervernek
            esp_mqtt_client_publish(client, "lezer/akcio", "p1_lott", 0, 1, 0);
            
            vTaskDelay(pdMS_TO_TICKS(500)); // Újratöltési idő (debounce)
        }
    }
}

void app_main(void) {
    shot_sem = xSemaphoreCreateBinary();
    
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << TRIGGER_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = true,
        .intr_type = GPIO_INTR_NEGEDGE
    };
    gpio_config(&io_conf);
    gpio_set_direction(IR_LED_PIN, GPIO_MODE_OUTPUT);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(TRIGGER_PIN, trigger_isr, NULL);

    // MQTT inicializálás (rövidítve a tanári mintád alapján)
    esp_mqtt_client_config_t mqtt_cfg = { .broker.address.uri = "mqtt://petermqtt.local" };
    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_start(client);

    xTaskCreate(shot_task, "Shot", 4096, NULL, 5, NULL);
}