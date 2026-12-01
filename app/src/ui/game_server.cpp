#include "game_server.h"
#include "../common/wisp.h"
#include <arpa/inet.h>
#include <cstdio>
#include <cstring>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>
namespace wisp::game_server {
namespace {
const char *mime(const std::string &p) {
    if (p.ends_with(".html")) return "text/html; charset=utf-8";
    if (p.ends_with(".js")) return "application/javascript";
    if (p.ends_with(".wasm")) return "application/wasm";
    return "application/octet-stream";
}
void client(int fd) {
    char req[4096] = {};
    if (recv(fd, req, sizeof(req) - 1, 0) <= 0) { close(fd); return; }
    std::string path = "/index.html";
    if (strncmp(req, "GET ", 4) == 0) {
        const char *sp = strchr(req + 4, ' ');
        if (sp) {
            path.assign(req + 4, sp - (req + 4));
            size_t q = path.find('?');
            if (q != std::string::npos) path.resize(q);
            if (path == "/") path = "/index.html";
        }
    }
    if (path.find("..") != std::string::npos) { close(fd); return; }
    FILE *f = fopen((std::string(WISP_APP "/game") + path).c_str(), "rb");
    if (!f) { send(fd, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n", 45, 0); close(fd); return; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    char hdr[512];
    int hlen = snprintf(hdr, sizeof(hdr), "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %ld\r\nConnection: close\r\n\r\n", mime(path), sz);
    send(fd, hdr, hlen, 0);
    std::vector<char> buf(65536);
    while (size_t r = fread(buf.data(), 1, buf.size(), f)) {
        for (size_t off = 0; off < r; ) {
            ssize_t s = send(fd, buf.data() + off, r - off, 0);
            if (s <= 0) { fclose(f); close(fd); return; }
            off += s;
        }
    }
    fclose(f); close(fd);
}
}
void start() {
    std::thread([] {
        int srv = socket(AF_INET, SOCK_STREAM, 0), opt = 1;
        setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(8080); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(srv, (sockaddr *)&a, sizeof(a)) < 0 || listen(srv, 16) < 0) { close(srv); return; }
        while (true) { int c = accept(srv, nullptr, nullptr); if (c >= 0) std::thread(client, c).detach(); }
    }).detach();
}
}
