// O bionic só tem execinfo.h a partir da API 33: o mesmo backtrace da glibc feito com o desenrolador da libunwind, para a API 28.
#pragma once
#if __ANDROID_API__ >= 33
#include_next <execinfo.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#include <unwind.h>
#include <cstdio>

struct TwinBacktrace
{
    void** frames;
    int count;
    int size;
};

inline int backtrace(void** frames, int size)
{
    TwinBacktrace trace{frames, 0, size};
    _Unwind_Backtrace(
        [](_Unwind_Context* context, void* data) -> _Unwind_Reason_Code
        {
            auto* t = static_cast<TwinBacktrace*>(data);
            if (t->count >= t->size)
            {
                return _URC_END_OF_STACK;
            }
            t->frames[t->count++] = reinterpret_cast<void*>(_Unwind_GetIP(context));
            return _URC_NO_REASON;
        },
        &trace);
    return trace.count;
}

inline void backtrace_symbols_fd(void* const* frames, int count, int fd)
{
    for (int i = 0; i < count; i++)
    {
        Dl_info info{};
        dladdr(frames[i], &info);
        char line[512];
        int length = std::snprintf(line, sizeof(line), "%s(%s) [%p +%#lx]\n", info.dli_fname ? info.dli_fname : "?",
                                   info.dli_sname ? info.dli_sname : "", frames[i],
                                   static_cast<unsigned long>(static_cast<char*>(frames[i]) - static_cast<char*>(info.dli_fbase)));
        ::write(fd, line, static_cast<size_t>(length));
    }
}
#endif
