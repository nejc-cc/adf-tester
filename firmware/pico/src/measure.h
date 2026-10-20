#pragma once
#include <stdint.h>

// All sequences report through proto (events) and leave IR off, white LED off.
void measure_light();      // {"ev":"light"}
void measure_calibrate();  // reference without a filter in the holder
void measure_darken();     // darkening, cfg.reps repetitions
void measure_open();       // opening after the IR stops
void measure_threshold();  // lowest IR current that still darkens the filter

// Set by the command loop when {"cmd":"abort"} arrives; checked between steps.
extern volatile bool abort_requested;
void poll_abort();  // reads pending commands during long sequences, honours only "abort"
