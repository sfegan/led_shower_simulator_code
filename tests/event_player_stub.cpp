#include "event_player.hpp"
uint32_t EventPlayer::clock_hz(){return 150000000;} void EventPlayer::start(uint32_t){} void EventPlayer::finish(){} void EventPlayer::stop(){} uint32_t* EventPlayer::get_free_buffer(){return nullptr;} void EventPlayer::play_buffer(size_t,uint32_t,uint32_t){} void EventPlayer::poll(){} void EventPlayer::idle(){}
