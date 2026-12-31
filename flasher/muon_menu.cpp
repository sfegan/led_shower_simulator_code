#include <algorithm>
#include <cmath>

#include "board.hpp"
#include "build_date.hpp"
#include "event_dispatcher.hpp"
#include "input_menu.hpp"
#include "muon_menu.hpp"
#include "pixel_keys.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    constexpr int MIN_DIAMETER = 3;
    constexpr int MAX_DIAMETER = 13;

    // Largest fraction of the time that events can use. Above this they would no longer
    // be random.
    constexpr double MAX_BUSY = 0.9;
}

MuonMenu::MuonMenu():
    EventMenu(make_menu_items(), "Cosmic rays and muons", { MIP_SCALE, MIP_TRIM, MIP_COSMIC_RATE })
{
    set_setting_values(false);
    set_progress_values(false);
}

std::vector<SimpleItemValueMenu::MenuItem> MuonMenu::make_menu_items()
{
    std::vector<SimpleItemValueMenu::MenuItem> menu_items(MIP_NUM_ITEMS);
    menu_items.at(MIP_COSMICS)     = {"Number of cosmic rays", 10, ""};
    menu_items.at(MIP_MUONS)       = {"Number of muons", 10, ""};
    menu_items.at(MIP_GAPS)        = {"Gaps, when events were not ready in time", 10, ""};
    menu_items.at(MIP_RATE)        = {"Average rate of both since start", 11, ""};
    menu_items.at(MIP_BUSY)        = {"Time needed by board to prepare events", 7, ""};
    menu_items.at(MIP_VDIST)       = {"VDIST of muons (V)", 13, ""};

    menu_items.at(MIP_COSMIC_RATE) = {"c          : Rate of cosmic rays, e.g. 200, 2k", 11, ""};
    menu_items.at(MIP_MUON_RATE)   = {"u          : Rate of muons, e.g. 0.5, 10", 11, ""};
    menu_items.at(MIP_CENTER)      = {"p, cursors : Center of muons, fixed or RND", 3, ""};
    menu_items.at(MIP_DIAMETER)    = {"o          : Diameter of muons (pixels)", 2, ""};
    menu_items.at(MIP_INTENSITY)   = {"</m/>      : Intensity of muons (MAIN DAC)", 3, ""};
    menu_items.at(MIP_GRADIENT)    = {"g          : Gradient across muons", 4, ""};
    menu_items.at(MIP_SCALE)       = {"s          : SCALE DAC (VREF)", 3, ""};
    menu_items.at(MIP_TRIM)        = {"t          : TRIM DAC (VTRIM)", 3, ""};
    menu_items.at(MIP_RUN)         = {"E          : Start / stop events", 4, ""};
    menu_items.at(MIP_SAVE)        = {"Ctrl-w     : Save settings of this menu to flash", 0, ""};
    menu_items.at(MIP_EXIT)        = {"q          : Stop events and exit menu", 0, ""};
    return menu_items;
}

void MuonMenu::set_progress_values(bool draw)
{
    menu_items_[MIP_COSMICS].set_value(num_unmarked_);
    menu_items_[MIP_MUONS].set_value(num_marked_);
    menu_items_[MIP_GAPS].set_value(num_gaps_);
    menu_items_[MIP_RATE].set_value(average_rate_);
    menu_items_[MIP_RUN].set_onoff(running_);
    if(draw) {
        for(auto item : { MIP_COSMICS, MIP_MUONS, MIP_GAPS, MIP_RATE, MIP_RUN }) {
            draw_item_value(item);
        }
    }
}

void MuonMenu::set_setting_values(bool draw)
{
    auto rate = [](float value) { return value > 0 ? format_rate(value) : "off"; };
    menu_items_[MIP_BUSY].set_value(format_value("%.2f %%", 100*busy_fraction()));
    menu_items_[MIP_VDIST].set_value(settings_.gradient ?
        vdist(0) + "-" + vdist(settings_.intensity) : vdist(settings_.intensity));
    menu_items_[MIP_COSMIC_RATE].set_value(rate(settings_.cosmic_rate));
    menu_items_[MIP_MUON_RATE].set_value(rate(settings_.muon_rate));
    menu_items_[MIP_CENTER].set_value(settings_.random_center ? "RND" :
        pixel_name(settings_.center.row, settings_.center.col));
    menu_items_[MIP_DIAMETER].set_value(std::to_string(settings_.diameter));
    menu_items_[MIP_INTENSITY].set_value(std::to_string(settings_.intensity));
    menu_items_[MIP_GRADIENT].set_onoff(settings_.gradient);
    menu_items_[MIP_SCALE].set_value(std::to_string(scale_));
    menu_items_[MIP_TRIM].set_value(std::to_string(trim_));
    if(draw) {
        for(int item = MIP_BUSY; item < MIP_RUN; ++item) {
            if(item != MIP_EMPTY_LINE) {
                draw_item_value(item);
            }
        }
    }
}

double MuonMenu::busy_fraction() const
{
    const uint32_t clock_hz = EventPlayer::clock_hz();
    return settings_.cosmic_rate*MuonGenerator::cosmic_time(clock_hz)
        + settings_.muon_rate*MuonGenerator::muon_time(settings_, clock_hz);
}

float MuonMenu::max_cosmic_rate() const
{
    const uint32_t clock_hz = EventPlayer::clock_hz();
    return std::max(MAX_BUSY - settings_.muon_rate*MuonGenerator::muon_time(settings_, clock_hz), 0.0)
        /MuonGenerator::cosmic_time(clock_hz);
}

float MuonMenu::max_muon_rate() const
{
    const uint32_t clock_hz = EventPlayer::clock_hz();
    return std::max(MAX_BUSY - settings_.cosmic_rate*MuonGenerator::cosmic_time(clock_hz), 0.0)
        /MuonGenerator::muon_time(settings_, clock_hz);
}

void MuonMenu::set_first_pixel(int row, int col)
{
    if(not board::is_pixel_fitted(settings_.center.row, settings_.center.col)) {
        settings_.center = { row, col }; // Version of board has changed
    }
}

void MuonMenu::limit_settings()
{
    settings_.intensity = std::min(settings_.intensity, max_main_dac());
    // Larger muons may take too long for the present rates
    settings_.muon_rate = std::min(settings_.muon_rate, max_muon_rate());
}

uint64_t MuonMenu::min_interval(uint32_t clock_hz) const
{
    return MuonGenerator::cosmic_time(clock_hz)*clock_hz;
}

const char* MuonMenu::reason_not_to_start() const
{
    if(settings_.cosmic_rate <= 0 and settings_.muon_rate <= 0) {
        return "The rates of cosmic rays and muons are both zero";
    }
    if(settings_.muon_rate > 0 and not settings_.random_center and MuonGenerator::num_fitted(
            MuonGenerator::ring(settings_.diameter), settings_.center) == 0) {
        return "None of the pixels of the muon are on this board";
    }
    return nullptr;
}

void MuonMenu::start_dispatcher(uint32_t clock_hz, uint64_t min_interval, uint32_t seed)
{
    generator_.configure(settings_, max_main_dac(), clock_hz, seed);
    EventDispatcher::instance().start(&generator_, scale_, trim_);
}

void MuonMenu::input_rate(float& rate, float max, int iitem)
{
    InplaceInputMenu::input_frequency_in_range(rate, 0, max, this, iitem, 10);
    if(rate > 0 and rate < MIN_FREQUENCY) {
        rate = MIN_FREQUENCY;
    }
}

EventMenu::KeyResult MuonMenu::process_setting_key(int key, int key_count)
{
    if(not settings_.random_center and process_pixel_keys(settings_.center.row,
            settings_.center.col, key, key_count)) {
        return KEY_ACCEPTED;
    }

    const int step = key_count >= 15 ? 5 : 1;
    switch(key) {
    case 'c':
    case 'C':
        input_rate(settings_.cosmic_rate, max_cosmic_rate(), MIP_COSMIC_RATE);
        return KEY_ACCEPTED;
    case 'u':
    case 'U':
        input_rate(settings_.muon_rate, max_muon_rate(), MIP_MUON_RATE);
        return KEY_ACCEPTED;
    case 'p':
    case 'P':
        settings_.random_center = not settings_.random_center;
        return KEY_ACCEPTED;
    case 'o':
    case 'O':
        settings_.diameter += 2;
        if(settings_.diameter > MAX_DIAMETER) {
            settings_.diameter = MIN_DIAMETER;
        }
        return KEY_ACCEPTED;
    case '<':
        decrease_value_in_range(settings_.intensity, 0, step, key_count==1);
        return KEY_ACCEPTED;
    case '>':
        increase_value_in_range(settings_.intensity, max_main_dac(), step, key_count==1);
        return KEY_ACCEPTED;
    case 'm':
    case 'M':
        InplaceInputMenu::input_value_in_range(settings_.intensity, 0, max_main_dac(),
            this, MIP_INTENSITY, 3);
        return KEY_ACCEPTED;
    case 'g':
    case 'G':
        settings_.gradient = not settings_.gradient;
        return KEY_ACCEPTED;
    case 's':
    case 'S':
    case 't':
    case 'T':
        return KEY_UNKNOWN; // Common to all types of event
    default:
        return KEY_REFUSED; // In particular those for the common frequency
    }
}

std::vector<int32_t> MuonMenu::get_saved_state()
{
    // Rates are stored in mHz
    return { int32_t(std::lround(settings_.cosmic_rate*1000.0)),
        int32_t(std::lround(settings_.muon_rate*1000.0)), settings_.diameter,
        settings_.random_center, settings_.intensity, settings_.gradient, scale_, trim_ };
}

bool MuonMenu::set_saved_state(const std::vector<int32_t>& state)
{
    if(state.size() != 8 or state[0] < 0 or state[1] < 0
            or state[2] < MIN_DIAMETER or state[2] > MAX_DIAMETER or state[2] % 2 == 0) {
        return false;
    }
    for(int i : { 4, 6, 7 }) {
        if(state[i] < 0 or state[i] > 255) {
            return false;
        }
    }
    settings_.cosmic_rate = state[0]*0.001f;
    settings_.muon_rate = state[1]*0.001f;
    settings_.diameter = state[2];
    settings_.random_center = state[3] != 0;
    settings_.intensity = state[4];
    settings_.gradient = state[5] != 0;
    scale_ = state[6];
    trim_ = state[7];
    settings_.cosmic_rate = std::min(settings_.cosmic_rate, max_cosmic_rate());
    apply_limits();
    set_setting_values(false);
    return true;
}

int32_t MuonMenu::get_version()
{
    return 0;
}

int32_t MuonMenu::get_supplier_id()
{
    return 0x4E4F554D; // "MUON"
}
