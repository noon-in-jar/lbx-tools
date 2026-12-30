#pragma once
#include <lsp/json/json.h>
#include <functional>
#include <string_view>

namespace lbx::lsp::wasm {
using Value = ::lsp::json::Value;
void start(const ::lsp::json::Array& args, std::function<void(Value)> diagnostics);
Value rpc(std::string_view method, const Value& params, int timeout = 0);
void stop();
void read(char* buffer, std::size_t size);
}
