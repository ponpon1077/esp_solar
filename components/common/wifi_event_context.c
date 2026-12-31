#include "wifi_event_context.h"


void set_connect_in_progress(wifi_event_context_t *ctx, bool value)   
{
    if (xSemaphoreTake(ctx->mutex, portMAX_DELAY) == pdTRUE) {
        ctx->connect_in_progress = value;
        xSemaphoreGive(ctx->mutex);
    }
}

void set_scan_in_progress(wifi_event_context_t *ctx, bool value)
{
    if (xSemaphoreTake(ctx->mutex, portMAX_DELAY) == pdTRUE) {
        ctx->scan_in_progress = value;
        xSemaphoreGive(ctx->mutex);
    }
}
