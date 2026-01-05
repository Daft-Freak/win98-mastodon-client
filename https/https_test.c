#include <stdio.h>
#include <string.h>

#include "https.h"

static FILE *output;

static void headerCallback(HTTPSClient *, const char *key, const char *value, void *)
{
    printf("Got header \"%s\" value: \"%s\"\n", key, value);
}

static void dataCallback(HTTPSClient *, const char *data, size_t len, void *)
{
    fwrite(data, len, 1, output);
}

int main(int argc, char *argv[])
{
    const char *url = "https://daft.games/";
    const char *outputName = NULL;

    // get args
    if(argc > 1)
        url = argv[1];
    if(argc > 2)
        outputName = argv[2];

    printf("get %s\n", url);

    if(outputName)
        printf("\tto %s\n", outputName);
    
    // parse url
    char host[100];
    const char *path = "/";

    // strip protocol
    const char *tmp = strstr(url, "//");
    if(tmp)
        tmp += 2;
    else
        tmp = url;

    const char *slash = strstr(tmp, "/");

    if(!slash)
    {
        // no path, copy url to host
        strncpy(host, tmp, sizeof(host));
    }
    else if(slash - tmp < sizeof(host))
    {
        // copy host part
        strncpy(host, tmp, slash - tmp);
        host[slash - tmp] = 0;

        path = slash;
    }
    else
    {
        printf("hostname is too long!\n");
        exit(1);
    }

    printf("host: %s, path: %s\n", host, path);

    // open output
    if(!outputName)
        output = stdout;
    else
        output = fopen(outputName, "w");

    // create client and make request
    printf("creating...\n");
    HTTPSClient *client = HTTPSClient_create();

    if(!client)
        return 1;

    HTTPSClient_setHeaderCallback(client, headerCallback);
    HTTPSClient_setDataCallback(client, dataCallback);
    
    printf("open...\n");
    if(HTTPSClient_open(client, host, 443))
    {
        printf("get...\n");
        if(HTTPSClient_get(client, path, ""))
            printf("status: %i\n", HTTPSClient_getStatus(client));

        printf("close...\n");
        HTTPSClient_close(client);
    }
    
    printf("destroying\n");
    
    HTTPSClient_destroy(client);

    return 0;
}