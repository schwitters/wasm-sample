#include "worker.h"

// Stubs for freestanding WebAssembly linking
void abort(void) {
    __builtin_trap();
}

void *realloc(void *ptr, size_t size) {
    (void)ptr;
    (void)size;
    return (void*)0;
}

void worker_do_work(uint32_t total_steps) {
    for (uint32_t i = 1; i <= total_steps; ++i) {
        // Simulate some work
        volatile uint32_t counter = 0;
        for (volatile uint32_t j = 0; j < 1000000; ++j) {
            counter++;
        }
        
        // Report progress back to the host
        worker_report_progress(i);
    }
}
