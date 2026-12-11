#pragma once

#include <stdexcept>

inline void CheckTest(bool result, const char* what)
{
    if (!result) throw std::runtime_error(what);
}

template <class Exception> void ExpectError(auto action, const char* what)
{
    try
    {
        action();
    }
    catch (const Exception&)
    {
        return;
    }
    throw std::runtime_error(what);
}
