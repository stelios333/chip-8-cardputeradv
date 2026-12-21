#pragma once
#include <array>
#include <map>

using OptionMap = std::map<int, const char*>;

inline OptionMap::const_iterator option_next_wrap(const OptionMap* m, OptionMap::const_iterator it) {
    ++it;
    return (it == m->end()) ? m->begin() : it;
}

inline OptionMap::const_iterator option_prev_wrap(const OptionMap* m, OptionMap::const_iterator it) {
    if (it == m->begin())
        it = m->end();
    return std::prev(it);
}

struct MenuOption
{
    const char *name;
    int name_len;
    int default_value;
    // All of these get ignored when using an option map
    int max_value;
    int min_value;
    int step; 
    const OptionMap* const value_map;
    MenuOption(const char *name, int default_value = 0, int max_value = 1, int min_value = 0, int step = 1,
    const OptionMap* const value_map = nullptr) : 
    name(name), name_len(strlen(name)), default_value(default_value), max_value(max_value), min_value(min_value), step(step), value_map(value_map) {};

    ~MenuOption() = default;
};

const OptionMap scale_map = {
    {1, "1x"},
    {2, "2x"},
    {3, "3x"},
    {4, "fullscreen"}
};

const OptionMap brightness_map = {
    {0x3f, "25%"},
    {0x7F, "50%"},
    {0xBF, "75%"},
    {0xFF, "100%"},
};

const OptionMap audio_vol_map = {
    {0x00, "mute"},
    {0x25, "15%"},
    {0x40, "25%"},
    {0x80, "50%"},
    {0xC0, "75%"},
    {0xFF, "100%"}
};

const OptionMap spi_clock_map = {
    {40000000, "40mhz"},
    {60000000, "60mhz"},
    {80000000, "80mhz"},
};


const OptionMap audio_wf_map = {
    {1, "sin"},
    {2, "sqr"},
};

const std::array settings_arr = {MenuOption("Shift quirk"), MenuOption("Memory quirk"), MenuOption("Wrap sprites", 0), MenuOption("Turbo"), 
                                MenuOption("Volume", 0x80, 0xCF, 0x7F, 16, &audio_vol_map),
                                MenuOption("Audio waveform", 1, 2, 1, 1, &audio_wf_map),
                                MenuOption("Scale", 3, 4, 1, 1, &scale_map),
                                MenuOption("Brightness", 0xFF, 0, 0, 0, &brightness_map),
                                MenuOption("LCD SPI clock", 40000000, 0, 0, 0, &spi_clock_map)
                            };