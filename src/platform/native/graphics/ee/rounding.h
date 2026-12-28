#pragma once

// The VU's arithmetic rounds toward zero: the mode set for a run (a VU program, a macro instruction) and the one before put back
// after it. On x86-64 only SSE's rounding bits (MXCSR's) are set, where the floats are computed: the C library's
// fegetround/fesetround also read and set the x87's control word, through MinGW's __mingw_setfp, which cost VU1's thread 4% of
// its time at each program's start and end
#include <cfenv>
#if defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

namespace Ee
{
#if defined(__aarch64__)
// arm64: FPCR's rounding bits (23-22, 0 to nearest, 3 toward zero) read and written in place, and written only when they change
// (a write waits for the floating point work before it): bionic's fegetround and fesetround are calls into libm
class FpcrRounding
{
public:
    explicit FpcrRounding(unsigned long mode)
    {
        asm volatile("mrs %0, fpcr" : "=r"(saved_));
        const unsigned long wanted = (saved_ & ~(3ul << 22)) | mode << 22;
        changed_ = wanted != saved_;
        if (changed_)
        {
            asm volatile("msr fpcr, %0" : : "r"(wanted) : "memory");
        }
    }
    ~FpcrRounding()
    {
        if (changed_)
        {
            asm volatile("msr fpcr, %0" : : "r"(saved_) : "memory");
        }
    }
    FpcrRounding(const FpcrRounding&) = delete;
    FpcrRounding& operator=(const FpcrRounding&) = delete;

private:
    unsigned long saved_;
    bool changed_;
};
#endif

class RoundTowardZero
{
public:
#if defined(__x86_64__) || defined(_M_X64)
    RoundTowardZero() : saved_(_mm_getcsr()) { _mm_setcsr(saved_ | 0x6000u); }
    ~RoundTowardZero() { _mm_setcsr(saved_); }

private:
    unsigned int saved_;
#elif defined(__aarch64__)
    RoundTowardZero() : rounding_(3) {}

private:
    FpcrRounding rounding_;
#else
    RoundTowardZero() : saved_(std::fegetround()) { std::fesetround(FE_TOWARDZERO); }
    ~RoundTowardZero() { std::fesetround(saved_); }

private:
    int saved_;
#endif

public:
    RoundTowardZero(const RoundTowardZero&) = delete;
    RoundTowardZero& operator=(const RoundTowardZero&) = delete;
};

// The GS's work rounds to nearest (a kick made inside a VU1 program's run): the same, the other way
class RoundToNearest
{
public:
#if defined(__x86_64__) || defined(_M_X64)
    RoundToNearest() : saved_(_mm_getcsr()) { _mm_setcsr(saved_ & ~0x6000u); }
    ~RoundToNearest() { _mm_setcsr(saved_); }

private:
    unsigned int saved_;
#elif defined(__aarch64__)
    RoundToNearest() : rounding_(0) {}

private:
    FpcrRounding rounding_;
#else
    RoundToNearest() : saved_(std::fegetround()) { std::fesetround(FE_TONEAREST); }
    ~RoundToNearest() { std::fesetround(saved_); }

private:
    int saved_;
#endif

public:
    RoundToNearest(const RoundToNearest&) = delete;
    RoundToNearest& operator=(const RoundToNearest&) = delete;
};
}
