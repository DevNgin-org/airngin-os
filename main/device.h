#pragma once
static const an_channel channels_config[] = {
    {"temperature", -1, false, false, "number", "25", "", -40, 125},
    {"fan", -1, false, false, "enum", "auto", "|auto|low|high|", 0, 1}};
static const unsigned periods[] = {5, 0};
static const an_rule rules[] = {{0, 1, 1, "28", "high"}, {0, 2, 1, "24", "low"}};
#define AIRNGIN_RELAY()                                                                            \
    do {                                                                                           \
        an_design(rules, 2, periods);                                                              \
        an_begin(channels_config, 2);                                                              \
    } while (0)
