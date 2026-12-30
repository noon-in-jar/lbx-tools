#include "bridge.h"
#include <emscripten.h>
#include <lsp/io/stream.h>
#include <cstdlib>
#include <memory>

namespace lbx::lsp::wasm {
namespace {
std::function<void(Value)> publish;
EM_JS(void, launch, (const char* args), {
    require('./clangd/bridge.cjs').start(JSON.parse(UTF8ToString(args)));
});
EM_JS(char*, request, (const char* method, const char* params, int timeout), {
    const reply = require('./clangd/bridge.cjs').rpc(UTF8ToString(method), JSON.parse(UTF8ToString(params)), timeout);
    return reply === null ? 0 : stringToNewUTF8(JSON.stringify(reply));
});
EM_JS(int, nextInput, (char* buffer, int size), {
    const result = require('./clangd/bridge.cjs').read(HEAPU8.subarray(buffer, buffer + size));
    return typeof result === 'number' ? result : -stringToNewUTF8(JSON.stringify(result));
});
Value decode(char* data) {
    std::unique_ptr<char, decltype(&std::free)> owned(data, std::free);
    return data ? ::lsp::json::parse(data) : Value(nullptr);
}
}
void start(const ::lsp::json::Array& args, std::function<void(Value)> diagnostics) {
    publish = std::move(diagnostics);
    launch(::lsp::json::stringify(args).c_str());
}
Value rpc(std::string_view method, const Value& params, int timeout) {
    return decode(request(std::string(method).c_str(), ::lsp::json::stringify(params).c_str(), timeout));
}
void stop() {
    publish = {};
}
void read(char* buffer, std::size_t size) {
    while (size) {
        const int n = nextInput(buffer, static_cast<int>(size));
        if (n == 0) throw ::lsp::io::Error("standard input closed or truncated");
        if (n < 0) {
            auto params = decode(reinterpret_cast<char*>(-n));
            if (publish) publish(std::move(params));
        } else {
            buffer += n;
            size -= n;
        }
    }
}
}
