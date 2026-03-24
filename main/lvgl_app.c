/**
 * @file lvgl_app.c
 * @brief Implementação da integração do LVGL com display e touch.
 */

#include "lvgl_app.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "st7796_port.h"

/** @brief Tag de log do módulo LVGL. */
static const char *TAG = "lvgl_app";

/** @brief Período do tick do LVGL em milissegundos. */
#define LVGL_TICK_PERIOD_MS     (2U)

/** @brief Período máximo do loop do handler do LVGL em milissegundos. */
#define LVGL_TASK_PERIOD_MS     (5U)

/** @brief Handle global do LCD usado pelos callbacks do LVGL. */
static st7796_handle_t s_lcd = NULL;

/** @brief Handle global do touch usado pelos callbacks do LVGL. */
static ft6336u_handle_t s_touch = NULL;

/** @brief Timer periódico que alimenta o tick interno do LVGL. */
static esp_timer_handle_t s_lvgl_tick_timer = NULL;

/**
 * @brief Callback periódica que incrementa o tick interno do LVGL.
 *
 * @param[in] arg Contexto não utilizado.
 */
static void lvgl_tick_cb(void *arg)
{
    (void)arg;
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}

/**
 * @brief Callback de leitura do touch para o LVGL.
 *
 * @param[in] indev Dispositivo de entrada do LVGL.
 * @param[out] data Estrutura preenchida com o estado do toque.
 */
static void lvgl_touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    ft6336u_touch_data_t touch_data = {0};
    (void)indev;

    if (!s_touch || ft6336u_read_touch_data(s_touch, &touch_data) != ESP_OK || touch_data.touch_count == 0 || !touch_data.points[0].pressed) {
        data->state = LV_INDEV_STATE_RELEASED;
        return;
    }

    data->state = LV_INDEV_STATE_PRESSED;
    data->point.x = (int16_t)touch_data.points[0].x;
    data->point.y = (int16_t)touch_data.points[0].y;
}

/**
 * @brief Callback de evento do botão da demo para validar o touch.
 *
 * @param[in] e Evento gerado pelo LVGL.
 */
static void demo_button_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *button = lv_event_get_target_obj(e);

    if (code == LV_EVENT_PRESSED) {
        lv_obj_set_style_bg_color(button, lv_color_hex(0xDC2626), LV_PART_MAIN);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        lv_obj_set_style_bg_color(button, lv_color_hex(0x1D4ED8), LV_PART_MAIN);
    }
}

/**
 * @brief Callback de flush do LVGL para enviar uma área renderizada ao ST7796.
 *
 * @param[in] display Display do LVGL que solicitou o flush.
 * @param[in] area Área retangular atualizada.
 * @param[in] px_map Buffer de pixels RGB565 produzido pelo LVGL.
 */
static void lvgl_flush_cb(lv_display_t *display, const lv_area_t *area, uint8_t *px_map)
{
    const uint16_t x_start = (uint16_t)area->x1;
    const uint16_t y_start = (uint16_t)area->y1;
    const uint16_t x_end = (uint16_t)(area->x2 + 1);
    const uint16_t y_end = (uint16_t)(area->y2 + 1);

    ESP_ERROR_CHECK(st7796_draw_bitmap_blocking(s_lcd, x_start, y_start, x_end, y_end, px_map));
    lv_display_flush_ready(display);
}

/**
 * @brief Monta a interface gráfica simples de demonstração.
 */
static void lvgl_create_demo_ui(void)
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x101820), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "ST7796 + LVGL 9");
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);

    lv_obj_t *subtitle = lv_label_create(screen);
    lv_label_set_text(subtitle, "ESP32-S3 / Intel 8080 8-bit / DMA");
    lv_obj_set_style_text_color(subtitle, lv_color_hex(0x8FD3FF), LV_PART_MAIN);
    lv_obj_align_to(subtitle, title, LV_ALIGN_OUT_BOTTOM_MID, 0, 12);

    lv_obj_t *button = lv_button_create(screen);
    lv_obj_set_size(button, 180, 56);
    lv_obj_align(button, LV_ALIGN_CENTER, 0, 20);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x1D4ED8), LV_PART_MAIN);
    lv_obj_set_style_radius(button, 12, LV_PART_MAIN);
    lv_obj_add_event_cb(button, demo_button_event_cb, LV_EVENT_ALL, NULL);

    lv_obj_t *button_label = lv_label_create(button);
    lv_label_set_text(button_label, "Driver Ativo");
    lv_obj_center(button_label);

    lv_obj_t *footer = lv_label_create(screen);
    lv_label_set_text(footer, "Flush parcial com buffer DMA");
    lv_obj_set_style_text_color(footer, lv_color_hex(0xD1D5DB), LV_PART_MAIN);
    lv_obj_align(footer, LV_ALIGN_BOTTOM_MID, 0, -20);
}

/**
 * @brief Inicializa o display e o dispositivo de entrada do LVGL.
 */
static void lvgl_init_runtime(void)
{
    const size_t draw_buffer_pixels = (size_t)ST7796_H_RES * (size_t)ST7796_DRAW_BUFFER_LINES;
    const size_t draw_buffer_size = draw_buffer_pixels * sizeof(uint16_t);
    void *buf1 = NULL;
    void *buf2 = NULL;
    lv_display_t *display = NULL;
    lv_indev_t *indev = NULL;

    lv_init();

    buf1 = st7796_alloc_dma_buffer(s_lcd, draw_buffer_size);
    buf2 = st7796_alloc_dma_buffer(s_lcd, draw_buffer_size);
    ESP_ERROR_CHECK(buf1 ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(buf2 ? ESP_OK : ESP_ERR_NO_MEM);

    display = lv_display_create(ST7796_H_RES, ST7796_V_RES);
    ESP_ERROR_CHECK(display ? ESP_OK : ESP_FAIL);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(display, lvgl_flush_cb);
    lv_display_set_buffers(display, buf1, buf2, draw_buffer_size, LV_DISPLAY_RENDER_MODE_PARTIAL);

    indev = lv_indev_create();
    ESP_ERROR_CHECK(indev ? ESP_OK : ESP_FAIL);
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, lvgl_touch_read_cb);

    const esp_timer_create_args_t timer_args = {
        .callback = lvgl_tick_cb,
        .name = "lvgl_tick",
    };
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &s_lvgl_tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(s_lvgl_tick_timer, LVGL_TICK_PERIOD_MS * 1000ULL));
}

/**
 * @brief Task dedicada ao processamento do LVGL.
 *
 * @param[in] arg Contexto não utilizado.
 */
static void lvgl_task(void *arg)
{
    (void)arg;

    lvgl_create_demo_ui();
    ESP_LOGI(TAG, "LVGL 9 integrado ao ST7796.");

    while (true) {
        uint32_t delay_ms = lv_timer_handler();
        if (delay_ms > LVGL_TASK_PERIOD_MS) {
            delay_ms = LVGL_TASK_PERIOD_MS;
        }
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }
}

/**
 * @brief Inicializa o LVGL, a demo visual e a task dedicada da interface.
 */
void lvgl_app_start(st7796_handle_t lcd, ft6336u_handle_t touch)
{
    s_lcd = lcd;
    s_touch = touch;

    ESP_ERROR_CHECK(s_lcd ? ESP_OK : ESP_ERR_INVALID_ARG);
    lvgl_init_runtime();
    xTaskCreate(lvgl_task, "lvgl", ST7796_LVGL_TASK_STACK_SIZE, NULL, ST7796_LVGL_TASK_PRIORITY, NULL);
}
