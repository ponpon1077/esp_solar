#pragma once
#include <stdbool.h>

typedef struct {
    bool scan_in_progress;
    bool connect_on_sta_start;
} wifi_event_context_t;
