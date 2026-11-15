#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// xml documents represented as plain maps. a node map holds its tag name, an
// attribute map of text to text, and a content list of text strings and child
// nodes in document order. the parser keeps entity decoded text and the writer
// emits compact markup with escaped text.
extern const native_entry xml_native_table[];
extern const std::size_t xml_native_count;

} // namespace virex
