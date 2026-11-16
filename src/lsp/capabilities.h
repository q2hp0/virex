#pragma once

#include "common/json_writer.h"

namespace virex {
namespace lsp {

// the result of the initialize request. capabilities advertise only features
// the dispatcher actually answers, because a client that gets a yes and then
// an error makes the server look broken.
json_value initialize_result();
json_value server_capabilities();

} // namespace lsp
} // namespace virex
