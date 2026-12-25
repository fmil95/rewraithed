/*
 * Fixed-point helpers for the C versions of the game's hand-written assembly.
 * 4096 is 1.0. They round and overflow like the PSX's CPU and GTE, which the
 * results of the game depend on.
 */
#ifndef REWRAITHED_HASM_MATH_H
#define REWRAITHED_HASM_MATH_H

/* sine table of the game (VM.c): sines from 0, cosines from 1024 */
extern short ecostable[];

/*
 * An argument that is only read. The game can pass a member of a NULL structure
 * here, for example the rotation of an instance without an intro. On the PSX
 * that reads low RAM. Here it reads zeros, as tools/hasm2c.py does.
 */
static inline const void *hasm_input(const void *argument)
{
    static const int zeros[8];

    return ((uintptr_t)argument < 0x10000) ? zeros : argument;
}

static inline int hasm_saturate16(int value)
{
    if (value > 32767)
    {
        return 32767;
    }

    if (value < -32768)
    {
        return -32768;
    }

    return value;
}

/* a * b, as the GTE does it: 16-bit factors, and a result that stays in 16 bits */
static inline int hasm_scale(int a, int b)
{
    return hasm_saturate16(((short)a * (short)b) >> 12);
}

/* ax * bx + ay * by + az * bz. The sum can need more than 32 bits. */
static inline int hasm_dot(const short *a, const short *b)
{
    return (int)(((long long)(a[0] * b[0]) + (a[1] * b[1]) + (a[2] * b[2])) >> 12);
}

/* The PSX divides by zero without an exception */
static inline int hasm_divide(int a, int b)
{
    if (b == 0)
    {
        return (a >= 0) ? -1 : 1;
    }

    if (b == -1)
    {
        return (int)(0u - (unsigned int)a);
    }

    return a / b;
}

static inline int hasm_sin(int angle)
{
    int value = ecostable[angle & 0x7FF];

    return (angle & 0x800) ? -value : value;
}

static inline int hasm_cos(int angle)
{
    int value = ecostable[(angle & 0x7FF) + 1024];

    return (angle & 0x800) ? -value : value;
}

#endif
