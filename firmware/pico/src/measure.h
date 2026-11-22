#pragma once
#include <stdint.h>

// All sequences report through proto (events) and leave IR off, white LED off.
void measure_light();      // {"ev":"light"}
void measure_calibrate();  // reference without a helmet, sensor at the distance it has with the helmet
void measure_darken();     // darkening, cfg.reps repetitions
void measure_open();       // opening after the IR stops
void measure_cycle();      // darkening and opening in every repetition (curves of the opening: "part":"open")
void measure_threshold();  // lowest IR current that still darkens the filter

// Set by the command loop when {"cmd":"abort"} arrives; checked between steps.
extern volatile bool abort_requested;
void poll_abort();  // reads pending commands during long sequences, honours only "abort"

// Live sensor view (not a measurement): {"ev":"live"} every 50 ms from loop(), other commands keep working.
// live_cmd() starts it, changes options and keeps it alive: {"wled":bool, "gain":"auto|hi|lo", "flash":true,
// "stop":true}. It ends with {"ev":"live_end"} on stop, abort, a measurement or 60 s without live_cmd().
void live_cmd(bool has_wled, bool wled_on, const char* gain, bool flash, bool stop);
void live_tick();
void live_stop(const char* why);
bool live_active();
