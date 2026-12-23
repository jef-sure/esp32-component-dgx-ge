#include "dgx_ge_freertos.h"

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void dgx_ge_pace(int64_t t0_us, uint32_t period_us)
{
    const int64_t spent = esp_timer_get_time() - t0_us;
    vTaskDelay(spent < (int64_t)period_us ? pdMS_TO_TICKS(((int64_t)period_us - spent) / 1000) + 1 : 1);
}
