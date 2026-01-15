#include "html_parser.hpp"

HTMLParser::HTMLParser()
{
    // create document
    auto res = CoCreateInstance(CLSID_DOMDocument30, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&doc));
    if(FAILED(res))
    {
        MessageBox(nullptr, "CoCreateInstance failed", "Error!", MB_OK | MB_ICONERROR);
        return;
    }

    doc->put_async(VARIANT_FALSE);
    doc->put_validateOnParse(VARIANT_FALSE);
    doc->put_resolveExternals(VARIANT_FALSE);
    doc->put_preserveWhiteSpace(VARIANT_TRUE);
}

HTMLParser::~HTMLParser()
{
    if(doc)
        doc->Release();
}

std::wstring HTMLParser::parseToText(std::string_view htmlStr)
{
    // need to add a wrapper element so multiple elements don't fail
    std::string docContent;
    docContent.reserve(htmlStr.size() + 13);
    docContent.append("<html>").append(htmlStr).append("</html>");

    // count how many <br> tags are in the original content
    int numBr = 0;
    size_t pos = 0;
    while(true)
    {
        pos = htmlStr.find("<br>", pos + 1);
        if(pos != std::string::npos)
            numBr++;
        else
            break;
    }

    // convert to wide
    std::wstring wStr;
    int size = MultiByteToWideChar(CP_UTF8, 0, docContent.c_str(), -1, nullptr, 0);

    if(size <= 0)
    {
        MessageBox(nullptr, "MultiByteToWideChar failed", "Error!", MB_OK | MB_ICONERROR);
        doc->Release();
        return L"";
    }

    // add some extra space for fixing up <br> tags
    size += numBr;

    wStr.resize(size);
    MultiByteToWideChar(CP_UTF8, 0, docContent.c_str(), -1, wStr.data(), size);

    // fixup <br> -> <br/>
    // (valid html, but this is an xml parser...)
    if(numBr)
    {
        while(true)
        {
            auto pos = wStr.find(L"<br>");
            if(pos == std::wstring::npos)
                break;

            pos += 3; // move to end

            // copy remaining data forwards
            int charCount = (wStr.size() - (pos + 1));
            memmove(wStr.data() + pos + 1, wStr.data() + pos, charCount * sizeof(wchar_t));
            // insert slash
            wStr[pos] = '/';
        }
    }

    // then to BSTR
    auto bstr = SysAllocString(wStr.c_str());

    if(!bstr)
        return L"";

    VARIANT_BOOL success = VARIANT_FALSE;

    auto res = doc->loadXML(bstr, &success);

    SysFreeString(bstr);

    if(FAILED(res) || !success)
    {
        MessageBox(nullptr, "loadXML failed", "Error!", MB_OK | MB_ICONERROR);
        return L"";
    }

    IXMLDOMNodeList *nodeList;

    res = doc->get_childNodes(&nodeList);

    std::wstring parsed;

    if(SUCCEEDED(res))
    {
        parsed = parseNodeListText(nodeList);
        nodeList->Release();
    }

    return parsed;
}

std::wstring HTMLParser::parseNodeListText(IXMLDOMNodeList *nodeList)
{
    std::wstring ret;
    LONG length;
    IXMLDOMNode *node;

    nodeList->get_length(&length);

    for(LONG i = 0; i < length; i++)
    {
        nodeList->get_item(i, &node);

        VARIANT_BOOL hasChildren;
        node->hasChildNodes(&hasChildren);

        BSTR nodeName;
        node->get_nodeName(&nodeName);

        if(hasChildren)
        {
            IXMLDOMNodeList *childNodeList;

            auto res = node->get_childNodes(&childNodeList);

            if(SUCCEEDED(res))
            {
                ret.append(parseNodeListText(childNodeList));
                childNodeList->Release();
            }

            // basic paragraph handling
            if(std::wstring_view(nodeName) == L"p")
                ret.append(L"\n\n");
        }
        else if(std::wstring_view(nodeName) == L"br") // <br> -> newline
            ret.append(L"\n");
        else // no children, get text
        {
            BSTR text;
            node->get_text(&text);
            ret.append(text);
            SysFreeString(text);
        }

        SysFreeString(nodeName);

        node->Release();
    }

    return ret;
}