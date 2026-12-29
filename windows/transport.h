#pragma once
// Some restricted Windows logon sessions cannot acquire Schannel credentials.
// Only on this specific failure, try the OpenSSL build in Git for Windows.
// Do not search PATH, the working directory, or the app directory for DLLs.
#define CURL_DISABLE_TYPECHECK
#include "vendor/curl/curl.h"
struct CurlApi {
    HMODULE mod = nullptr;
    S ca;
    decltype(&curl_easy_init) init = nullptr;
    decltype(&curl_easy_setopt) set = nullptr;
    decltype(&curl_easy_getinfo) info = nullptr;
    decltype(&curl_easy_perform) perform = nullptr;
    decltype(&curl_easy_cleanup) release = nullptr;
    decltype(&curl_slist_append) append = nullptr;
    decltype(&curl_slist_free_all) freeHeaders = nullptr;
    CurlApi() {
        PWSTR dir = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFiles, 0, nullptr, &dir)))
            return;
        fs::path path = fs::path(dir) / L"Git" / L"mingw64";
        CoTaskMemFree(dir);
        ca = utf((path / L"etc/ssl/certs/ca-bundle.crt").wstring());
        HMODULE h = LoadLibraryExW((path / L"bin" / L"libcurl-openssl-4.dll").c_str(), nullptr,
                                   LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!h)
            return;
#define LOAD_CURL(member, fn)                                                                                  \
    member = reinterpret_cast<decltype(member)>(GetProcAddress(h, #fn));                                       \
    if (!member)                                                                                               \
    return
        LOAD_CURL(init, curl_easy_init);
        LOAD_CURL(set, curl_easy_setopt);
        LOAD_CURL(info, curl_easy_getinfo);
        LOAD_CURL(perform, curl_easy_perform);
        LOAD_CURL(release, curl_easy_cleanup);
        LOAD_CURL(append, curl_slist_append);
        LOAD_CURL(freeHeaders, curl_slist_free_all);
        auto startup = (decltype(&curl_global_init))GetProcAddress(h, "curl_global_init");
        if (startup && startup(CURL_GLOBAL_DEFAULT) == CURLE_OK)
            mod = h;
#undef LOAD_CURL
    }
};
size_t receive(char *ptr, size_t size, size_t count, void *ctx) {
    auto &body = *(S *)ctx;
    auto n = size * count;
    if (body.size() + n > 16000000)
        return 0;
    try {
        body.append(ptr, n);
    } catch (...) {
        return 0;
    }
    return n;
}
Response alternate(const W &host, const W &path, const W &method, const S &body, const W &header) {
    static CurlApi api;
    if (!api.mod)
        throw W(
            L"Windows не смогла установить защищённое соединение. Перезапусти приложение в обычном сеансе.");
    auto c = api.init();
    if (!c)
        throw W(L"HTTPS недоступен");
    auto url = utf(L"https://" + host + path), verb = utf(method);
    Response response;
    curl_slist *headers = nullptr;
    size_t p = 0;
    while (p < header.size()) {
        auto q = header.find(L"\r\n", p);
        if (q == W::npos)
            break;
        headers = api.append(headers, utf(header.substr(p, q - p)).c_str());
        p = q + 2;
    }
    api.set(c, CURLOPT_URL, url.c_str());
    api.set(c, CURLOPT_CAINFO, api.ca.c_str());
    api.set(c, CURLOPT_SSL_VERIFYPEER, 1L);
    api.set(c, CURLOPT_SSL_VERIFYHOST, 2L);
    api.set(c, CURLOPT_FOLLOWLOCATION, 0L);
    api.set(c, CURLOPT_CONNECTTIMEOUT, 8L);
    api.set(c, CURLOPT_TIMEOUT, 20L);
    api.set(c, CURLOPT_HTTPHEADER, headers);
    api.set(c, CURLOPT_CUSTOMREQUEST, verb.c_str());
    if (!body.empty() || method == L"PUT" || method == L"POST") {
        api.set(c, CURLOPT_POSTFIELDSIZE, (long)body.size());
        api.set(c, CURLOPT_POSTFIELDS, body.data());
    }
    api.set(c, CURLOPT_WRITEFUNCTION, receive);
    api.set(c, CURLOPT_WRITEDATA, &response.data);
    CURLcode status = api.perform(c);
    long code = 0;
    curl_off_t retry = 0;
    api.info(c, CURLINFO_RESPONSE_CODE, &code);
    api.info(c, CURLINFO_RETRY_AFTER, &retry);
    response.status = code;
    response.retry = (int)retry;
    api.release(c);
    api.freeHeaders(headers);
    if (status != CURLE_OK)
        throw W(L"Нет связи со Spotify · HTTPS ") + to_wstring(status);
    return response;
}
