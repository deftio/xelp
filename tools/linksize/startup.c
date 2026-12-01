/* Minimal Cortex-M0 startup for the linked-size apps: a vector table and a
   reset handler that calls main().  No C library, no constructors. */
extern int main(void);
extern unsigned long _stack_top;
void Reset_Handler(void) { main(); for (;;) { } }
__attribute__((section(".isr_vector"), used))
void (* const vectors[2])(void) = { (void (*)(void))&_stack_top, Reset_Handler };
