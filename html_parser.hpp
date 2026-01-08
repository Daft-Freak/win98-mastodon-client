#pragma once

#include <string>
#include <string_view>

#include <msxml2.h>

// basic HTML->text
class HTMLParser final
{
public:
    HTMLParser();
    ~HTMLParser();

    std::wstring parseToText(std::string_view htmlStr);

private:
    std::wstring parseNodeListText(IXMLDOMNodeList *nodeList);

    IXMLDOMDocument *doc = nullptr;
};