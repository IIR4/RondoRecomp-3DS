/*
 * ARM11/ARMv6K coroutine context switch for New Nintendo 3DS.
 * Saves AAPCS callee-saved integer and VFP registers on each coroutine stack.
 */
#include "coroutine.h"

#include <stdint.h>
#include <stdlib.h>

#if !defined(__arm__) || defined(__aarch64__)
#error "coroutine_3ds.c must be compiled for 32-bit ARM"
#endif

enum { STACK_SIZE = 1 << 20, SAVED_WORDS = 25, RETURN_WORD = 24 };

struct Coroutine {
    void *at;
    void *stack;
    void (*run)(void);
};

static void *back;
static Coroutine *entered;

__asm__(
    ".syntax unified\n"
    ".arm\n"
    ".fpu vfp\n"
    ".text\n"
    ".align 2\n"
    ".global coroutine_switch\n"
    ".type coroutine_switch, %function\n"
    "coroutine_switch:\n"
    "    push {r4-r11, lr}\n"
    "    vpush {d8-d15}\n"
    "    mov r2, sp\n"
    "    str r2, [r0]\n"
    "    mov sp, r1\n"
    "    vpop {d8-d15}\n"
    "    ldmia sp!, {r4-r11, pc}\n"
    ".size coroutine_switch, .-coroutine_switch\n"
);

extern void coroutine_switch(void **mine, void *other);

static void start(void)
{
    entered->run();
    abort();
}

Coroutine *coroutine_new(void (*run)(void))
{
    if (!run) return NULL;
    Coroutine *c = malloc(sizeof *c);
    if (!c) return NULL;

    void *stack = malloc(STACK_SIZE);
    if (!stack) {
        free(c);
        return NULL;
    }

    uintptr_t top = ((uintptr_t)stack + STACK_SIZE) & ~(uintptr_t)7;
    uint32_t *at = (uint32_t *)top - SAVED_WORDS;
    for (int i = 0; i < SAVED_WORDS; ++i) at[i] = 0;
    at[RETURN_WORD] = (uint32_t)(uintptr_t)start;

    c->at = at;
    c->stack = stack;
    c->run = run;
    return c;
}

void coroutine_enter(Coroutine *c)
{
    if (!c) return;
    entered = c;
    coroutine_switch(&back, c->at);
}

void coroutine_leave(void)
{
    if (entered) coroutine_switch(&entered->at, back);
}

void coroutine_delete(Coroutine *c)
{
    if (!c) return;
    free(c->stack);
    free(c);
}
