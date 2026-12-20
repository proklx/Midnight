#include "protocol.h"
#include <cstring>
#include <string>

// very ud protocol
BOOL can_init_with_request(Class self, SEL cmd, id req) {
    if (!req)
        return NO;

    id (*msgSend_id)(id, SEL) = (id (*)(id, SEL))objc_msgSend;
    id url = msgSend_id(req, sel_registerName("URL"));
    if (!url)
        return NO;

    id abs_url = msgSend_id(url, sel_registerName("absoluteString"));
    if (!abs_url)
        return NO;

    const char* (*msgSend_cstr)(id, SEL) = (const char* (*)(id, SEL))objc_msgSend;
    const char* cstr = msgSend_cstr(abs_url, sel_registerName("UTF8String"));
    if (!cstr)
        return NO;

    for (const char* domain : EPIC_DOMAINS) {
        if (strstr(cstr, domain) != nullptr) {
            return YES;
        }
    }

    return NO;
}

BOOL can_init_with_task(Class self, SEL cmd, id task) {
    if (!task)
        return NO;

    id (*msgSend_id)(id, SEL) = (id (*)(id, SEL))objc_msgSend;
    id req = msgSend_id(task, sel_registerName("currentRequest"));
    if (!req) {
        req = msgSend_id(task, sel_registerName("originalRequest"));
        if (!req)
            return NO;
    }

    return can_init_with_request(self, sel_registerName("canInitWithRequest:"), req);
}

id canonical_request_for_request(Class self, SEL cmd, id request) {
    return request;
}

static void redirect_request(id self, id original_url, id request) {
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
    if (!self)
        return;

    id (*msgSend_id)(id, SEL) = (id (*)(id, SEL))objc_msgSend;
    id (*msgSend_id_id)(id, SEL, id) = (id (*)(id, SEL, id))objc_msgSend;
    void (*msgSend_void_id)(id, SEL, id) = (void (*)(id, SEL, id))objc_msgSend;
    void (*msgSend_void_id_id)(id, SEL, id, id) = (void (*)(id, SEL, id, id))objc_msgSend;

    id og_req = msgSend_id(self, sel_registerName("request"));
    if (!og_req) return;
    id request = msgSend_id(og_req, sel_registerName("mutableCopy"));
    if (!request) return;
    id url = msgSend_id(request, sel_registerName("URL"));
    if (!url) return;

    id path = msgSend_id(url, sel_registerName("path"));
    id query = msgSend_id(url, sel_registerName("query"));
    const char* (*msgSend_cstr)(id, SEL) = (const char* (*)(id, SEL))objc_msgSend;
    const char* path_cstr = path ? msgSend_cstr(path, sel_registerName("UTF8String")) : nullptr;

    const char* absolute_cstr = msgSend_cstr(url, sel_registerName("absoluteString"));
    bool is_partyhub =
        absolute_cstr &&
        (strstr(absolute_cstr, "/partyhub") != nullptr ||
         strstr(absolute_cstr, "/kairos/home") != nullptr ||
         strstr(absolute_cstr, "/app/partyhub") != nullptr);

    if (is_partyhub) {
        std::string target_url = absolute_cstr && strstr(absolute_cstr, "100.104.49.110")
            ? std::string(absolute_cstr)
            : std::string(BACKEND_URL) + "/partyhub";
        id ns_target = ((id (*)(id, SEL, const char*))objc_msgSend)(
            (id)objc_getClass("NSString"),
            sel_registerName("stringWithUTF8String:"),
            target_url.c_str()
        );
        id party_components = msgSend_id_id((id)objc_getClass("NSURLComponents"), sel_registerName("componentsWithString:"), ns_target);
        if (!party_components) return;
        id party_url = msgSend_id(party_components, sel_registerName("URL"));
        if (!party_url) return;
        msgSend_void_id(request, sel_registerName("setURL:"), party_url);

 
