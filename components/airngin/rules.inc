static const an_rule *automation;
static size_t rule_count;
static const unsigned *intervals;

typedef struct {
    TickType_t failed_at;
    uint8_t failures;
    bool latched;
} rule_state;
static rule_state rule_states[AN_LIMIT];
static TickType_t last_report[AN_LIMIT];
enum { RULE_MAX_ATTEMPTS = 4 };

void an_design(const an_rule *rules, size_t n, const unsigned *periods) {
    if (n > AN_LIMIT || (n && !rules))
        abort();
    memset(rule_states, 0, sizeof rule_states);
    memset(last_report, 0, sizeof last_report);
    automation = rules;
    rule_count = n;
    intervals = periods;
}

static void design_tick(void) {
    TickType_t now = xTaskGetTickCount();
    for (size_t i = 0; i < rule_count; i++) {
        const an_rule *r = &automation[i];
        const char *v = an_value(&channels[r->source]);
        bool hit = r->op == 0   ? !strcmp(v, r->when)
                   : r->op == 1 ? atof(v) > atof(r->when)
                                : atof(v) < atof(r->when);
        rule_state *s = &rule_states[i];
        if (!hit) {
            *s = (rule_state){0};
            continue;
        }
        if (s->latched || s->failures >= RULE_MAX_ATTEMPTS)
            continue;
        if (s->failures) {
            /* Compare elapsed ticks across wrap. Never retry twice in one tick. */
            unsigned delay_ms = 250U << (s->failures - 1);
            TickType_t wait = pdMS_TO_TICKS(delay_ms);
            if ((TickType_t)(now - s->failed_at) < (wait ? wait : 1U))
                continue;
        }
        if (an_apply(&channels[r->target], r->value, false)) {
            s->latched = true;
            s->failures = 0;
        } else {
            s->failed_at = now;
            s->failures++;
            ESP_LOGW(TAG, "Rule %u target %u apply failed (attempt %u/%u)%s", (unsigned)i,
                     r->target, (unsigned)s->failures, (unsigned)RULE_MAX_ATTEMPTS,
                     s->failures == RULE_MAX_ATTEMPTS ? ", retries exhausted" : "");
        }
    }
    if (!intervals)
        return;
    for (an_device *d = channels; d; d = d->next) {
        int i = d - channels;
        if (intervals[i] && now - last_report[i] >= pdMS_TO_TICKS(intervals[i] * 1000U)) {
            d->dirty = true;
            last_report[i] = now;
        }
    }
}
