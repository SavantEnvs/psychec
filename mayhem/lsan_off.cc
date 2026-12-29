// Leak detection is off by default for the fleet (ASan and UBSan stay active).
extern "C" int __lsan_is_turned_off() { return 1; }
