#include <charconv>

#include "timestamp.hpp"

void Timestamp::parse(std::string_view str)
{
    //"2026-01-08T17:03:44.991Z";

    if(str.size() < 23)
        return;

    if(str[4] != '-' || str[7] != '-' || str[10] != 'T' || str[13] != ':' || str[16] != ':' || str[19] != '.')
        return;

    int year, month, day, hours, minutes, seconds, fracSeconds;

    // parse up to seconds
    auto p = str.data();
    std::from_chars(p     , p +  4, year);
    std::from_chars(p +  5, p +  7, month);
    std::from_chars(p +  8, p + 10, day);
    std::from_chars(p + 11, p + 13, hours);
    std::from_chars(p + 14, p + 16, minutes);
    std::from_chars(p + 17, p + 19, seconds);

    // parse fractional part (1-3 chars)
    auto res = std::from_chars(p + 20, p + str.size(), fracSeconds);

    // convert to milliseconds
    if(fracSeconds < 10)
        fracSeconds *= 100;
    else if(fracSeconds < 100)
        fracSeconds *= 10;

    // parse timezone
    if(*res.ptr != 'Z')
    {
        // TODO
        printf("timezone!\n");
    }

    // cant use 64bit C time funcs, so use win32 FILETIME
    SYSTEMTIME sysTime;
    sysTime.wYear = year;
    sysTime.wMonth = month;
    sysTime.wDay = day;
    sysTime.wHour = hours;
    sysTime.wMinute = minutes;
    sysTime.wSecond = seconds;
    sysTime.wMilliseconds = fracSeconds;

    FILETIME fileTime;
    SystemTimeToFileTime(&sysTime, &fileTime);

    data = fileTime.dwLowDateTime | uint64_t(fileTime.dwHighDateTime) << 32;
}

std::string Timestamp::formatDate() const
{
    // get system time
    SYSTEMTIME sysTime;
    getSystemTime(sysTime);

    // TODO: convert to local time?

    // format using user locale
    std::string ret;

    // get length
    int numChars = GetDateFormat(LOCALE_USER_DEFAULT, 0, &sysTime, nullptr, nullptr, 0);
    
    if(!numChars)
        return ret;
    
    ret.resize(numChars);
    GetDateFormat(LOCALE_USER_DEFAULT, 0, &sysTime, nullptr, ret.data(), numChars);
    ret.pop_back();

    return ret;
}

std::string Timestamp::formatTime() const
{
    // get system time
    SYSTEMTIME sysTime;
    getSystemTime(sysTime);

    // TODO: convert to local time?

    // format using user locale
    std::string ret;

    // get length
    int numChars = GetTimeFormat(LOCALE_USER_DEFAULT, 0, &sysTime, nullptr, nullptr, 0);
    
    if(!numChars)
        return ret;
    
    ret.resize(numChars);
    GetTimeFormat(LOCALE_USER_DEFAULT, 0, &sysTime, nullptr, ret.data(), numChars);
    ret.pop_back();

    return ret;
}

void Timestamp::getSystemTime(SYSTEMTIME &sysTime) const
{
    // get file time
    FILETIME fileTime;
    fileTime.dwLowDateTime = data;
    fileTime.dwHighDateTime = data >> 32;

    // get system time
    FileTimeToSystemTime(&fileTime, &sysTime);
}