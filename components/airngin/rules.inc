static const an_rule *automation;
static size_t rule_count;
static const unsigned *intervals;
void an_design(const an_rule *rules, size_t n, const unsigned *periods) {
    if (n > AN_LIMIT || (n && !rules))
        abort();
    automation = rules;
    rule_count = n;
    intervals = periods;
}
static void design_tick(void) {
    static bool latched[AN_LIMIT];
    static TickType_t last[AN_LIMIT];
    TickType_t now = xTaskGetTickCount();
    for (size_t i = 0; i < rule_count; i++) {
        const an_rule *r = &automation[i];
        const char *v = an_value(&channels[r->source]);
        bool hit = r->op == 0   ? !strcmp(v, r->when)
                   : r->op == 1 ? atof(v) > atof(r->when)
                                : atof(v) < atof(r->when);
        if (hit && !latched[i])
            an_apply(&channels[r->target], r->value, false);
        latched[i] = hit;
    }
    if (!intervals)
        return;
    for (an_device *d = channels; d; d = d->next) {
        int i = d - channels;
        if (intervals[i] && now - last[i] >= pdMS_TO_TICKS(intervals[i] * 1000U)) {
            d->dirty = true;
            last[i] = now;
        }
    }
}
