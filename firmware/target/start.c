#include <stdint.h>
#define IO(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define PLACE(s) __attribute__((section(s),used))
extern char ram_load[], data_load[], data_start[], bss_start[], bss_end[], ram_size[];
extern void rom_copy(uintptr_t dst, const void *src, uintptr_t bytes);
extern void rom_fill(void *dst, int value, uintptr_t bytes);


/* 6940. Destination zero is executable SRAM. Use the same ROM ABI and
   integer destination as the reset code, never dereference a C null pointer. */
PLACE(".relocate") void relocate(void)
{
    rom_copy(0, ram_load, (uintptr_t)ram_size);
    rom_copy((uintptr_t)data_start, data_load, (uintptr_t)bss_start-(uintptr_t)data_start);
    rom_fill(bss_start,0,(uintptr_t)bss_end-(uintptr_t)bss_start);
    __asm__ volatile("fence.i" ::: "memory");
}

/* 68fc. Enable sources 1..42 in the per-hart bitmap. */
PLACE(".enable") void enable_irqs(void)
{
    unsigned hart;
    IO(0x10000000)=3;
    __asm__ volatile("csrs mie,%0" :: "r"(2048) : "memory");
    __asm__ volatile("csrr %0,mhartid" : "=r"(hart));
    volatile uint32_t *mask=(volatile uint32_t *)(0x10002000u+128*hart);
    for (unsigned n=1;n<=42;++n) mask[n/32] |= 1u<<(n%32);
}

PLACE(".mainloop") __attribute__((noreturn)) void run_application(void)
{
    __asm__ volatile("csrsi mstatus,8\ncsrs mie,%0" :: "r"(2048) : "memory");
    IO(0x20110120)=0;
    __asm__ volatile("jalr ra,0xf4(zero)" ::: "ra","memory");
    for (;;) __asm__ volatile("jalr ra,0x428(zero)" ::: "ra","memory");
}
