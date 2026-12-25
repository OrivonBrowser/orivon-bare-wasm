// What a program that can arm a timer exports, so that the host makes its loops take signals: a timer's signal must reach
// a loop that makes no call. An object of its own: only what links setitimer or timer_create brings it along.
__attribute__((export_name("__orivon_timers"))) void __orivon_timers(void) {}
