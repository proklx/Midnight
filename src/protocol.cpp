#include "protocol.h"
#include <cstring>

static BOOL is_epic_host(id host) {
    if (!host) return NO;

    id absHost = ((id (*)(id, SEL))objc_msgSend)(host, sel_registerName("absoluteString"));
    const char* hostString = ((const char* (*)(id, SEL))objc_msgSend)(
        absHost,
        sel_registerName("UTF8String")
    );
    if (!hostString) return NO;

    for (const char* domain : EPIC_DOMAINS) {
        if (strstr(hostString, domain) != nullptr) {
            return YES;
        }
    }
    return NO;
}

BOOL can_init_with_request(Class self, SEL cmd, id req) {
    if (!req) return NO;

    id url = ((id (*)(id, SEL))objc_msgSend)(req, sel_registerName("URL"));
    if (!url) return NO;

    id host = ((id (*)(id, SEL))objc_msgSend)(url, sel_registerName("host"));
    if (!host) return NO;

    const char* hostString = ((const char* (*)(id, SEL))objc_msgSend)(
        host,
        sel_registerName("UTF8String")
    );
    if (!hostString) return NO;

    for (const char* domain : EPIC_DOMAINS) {
        size_t domainLength = strlen(domain);
        size_t hostLength = strlen(hostString);

        if (hostLength == domainLength &&
            strncmp(hostString, domain, domainLength) == 0) {
            return YES;
        }

        if (hostLength > domainLength &&
            hostString[hostLength - domainLength - 1] == '.' &&
            strncmp(hostString + hostLength - domainLength, domain, domainLength) == 0) {
            return YES;
        }
    }

    return NO;
}

BOOL can_init_with_task(Class self, SEL cmd, id task) {
    if (!task) return NO;

    id req = ((id (*)(id, SEL))objc_msgSend)(task, sel_registerName("currentRequest"));
    if (!req) {
        req = ((id (*)(id, SEL))objc_msgSend)(task, sel_registerName("originalRequest"));
    }
    if (!req) return NO;

    return can_init_with_request(self, sel_registerName("canInitWithRequest:"), req);
}

id canonical_request_for_request(Class self, SEL cmd, id request) {
    return request;
}

static void redirect_request(id self, id request) {
    id client = ((id (*)(id, SEL))objc_msgSend)(self, sel_registerName("client"));
    if (!client) {
        ((void (*)(id, SEL))objc_msgSend)(request, sel_registerName("release"));
        return;
    }

    ((void (*)(id, SEL, id, id, id))objc_msgSend)(
        client,
        sel_registerName("URLProtocol:wasRedirectedToRequest:redirectResponse:"),
        self,
        request,
        nullptr
    );

    ((void (*)(id, SEL))objc_msgSend)(request, sel_registerName("release"));
}

void start_loading(id self, SEL cmd) {
    if (!self) return;

    id originalRequest = ((id (*)(id, SEL))objc_msgSend)(self, sel_registerName("request"));
    if (!originalRequest) return;

    id request = ((id (*)(id, SEL))objc_msgSend)(originalRequest, sel_registerName("mutableCopy"));
    if (!request) return;

    id url = ((id (*)(id, SEL))objc_msgSend)(request, sel_registerName("URL"));
    if (!url) {
        ((void (*)(id, SEL))objc_msgSend)(request, sel_registerName("release"));
        return;
    }

    id path = ((id (*)(id, SEL))objc_msgSend)(url, sel_registerName("path"));
    id query = ((id (*)(id, SEL))objc_msgSend)(url, sel_registerName("query"));

    id absoluteUrl = ((id (*)(id, SEL))objc_msgSend)(url, sel_registerName("absoluteString"));
    const char* absoluteString = ((const char* (*)(id, SEL))objc_msgSend)(
        absoluteUrl,
        sel_registerName("UTF8String")
    );

    bool exchangeRequest =
        absoluteString &&
        strstr(absoluteString, "accounts.epicgames.com") != nullptr &&
        strstr(absoluteString, "exchange") != nullptr;

    if (exchangeRequest) {
        id exchangeUrl = ((id (*)(id, SEL, const char*))objc_msgSend)(
            (id)objc_getClass("NSString"),
            sel_registerName("stringWithUTF8String:"),
            "http://100.104.49.110:3551/android/app/session"
        );
        id exchangeComponents = ((id (*)(id, SEL, id))objc_msgSend)(
            (id)objc_getClass("NSURLComponents"),
            sel_registerName("componentsWithString:"),
            exchangeUrl
        );
        if (exchangeComponents) {
            if (query) {
                ((void (*)(id, SEL, id))objc_msgSend)(
                    exchangeComponents,
                    sel_registerName("setQuery:"),
                    query
                );
            }
            id exchangeNewUrl = ((id (*)(id, SEL))objc_msgSend)(
                exchangeComponents,
                sel_registerName("URL")
            );
            if (exchangeNewUrl) {
                ((void (*)(id, SEL, id))objc_msgSend)(
                    request,
                    sel_registerName("setURL:"),
                    exchangeNewUrl
                );
                redirect_request(self, request);
                return;
            }
        }
    }

    bool loginRequest = false;
    bool partyHubRequest = false;

    if (absoluteString) {
        loginRequest =
            strstr(absoluteString, "/id/login") != nullptr ||
            strstr(absoluteString, "/id/authorize") != nullptr ||
            strstr(absoluteString, "/id/embedded/login") != nullptr ||
            strstr(absoluteString, "/id/register") != nullptr ||
            strstr(absoluteString, "/id/overlay/quick/minor/verify") != nullptr;

        partyHubRequest =
            strstr(absoluteString, "/partyhub") != nullptr ||
            strstr(absoluteString, "/kairos/home") != nullptr ||
            strstr(absoluteString, "/app/partyhub") != nullptr;
    }

    id backend = ((id (*)(id, SEL, const char*))objc_msgSend)(
        (id)objc_getClass("NSString"),
        sel_registerName("stringWithUTF8String:"),
        loginRequest ? LOGIN_URL : (partyHubRequest ? PARTYHUB_URL : BACKEND_URL)
    );
    id components = ((id (*)(id, SEL, id))objc_msgSend)(
        (id)objc_getClass("NSURLComponents"),
        sel_registerName("componentsWithString:"),
        backend
    );
    if (!components) {
        ((void (*)(id, SEL))objc_msgSend)(request, sel_registerName("release"));
        return;
    }

    if (path && !loginRequest) {
        ((void (*)(id, SEL, id))objc_msgSend)(
            components,
            sel_registerName("setPath:"),
            path
        );
    }
    if (query) {
        ((void (*)(id, SEL, id))objc_msgSend)(
            components,
            sel_registerName("setQuery:"),
            query
        );
    }

    id newUrl = ((id (*)(id, SEL))objc_msgSend)(components, sel_registerName("URL"));
    if (!newUrl) {
        ((void (*)(id, SEL))objc_msgSend)(request, sel_registerName("release"));
        return;
    }

    ((void (*)(id, SEL, id))objc_msgSend)(
        request,
        sel_registerName("setURL:"),
        newUrl
    );

    redirect_request(self, request);
}

void stop_loading(id self, SEL cmd) {
    // Nothing to clean up.
}
