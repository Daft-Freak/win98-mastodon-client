#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include <windows.h>

class Timestamp final
{
public:
    void parse(std::string_view str);

    std::string formatDate() const;
    std::string formatTime() const;

private:
    void getSystemTime(SYSTEMTIME &sysTime) const;

    uint64_t data = 0;
};