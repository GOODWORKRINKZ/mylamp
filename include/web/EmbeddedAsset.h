#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace lamp::web {

struct EmbeddedAsset {
  const uint8_t* data;
  size_t length;
  const char* contentType;
  const char* contentEncoding;
  // ETag with its quotes; changes together with the content. nullptr: the asset is not cached.
  const char* tag;
};

static constexpr char kGzipContentEncoding[] = "gzip";

inline EmbeddedAsset makeEmbeddedAsset(const uint8_t* data, size_t length, const char* contentType,
                                       const char* contentEncoding = nullptr,
                                       const char* tag = nullptr) {
  return EmbeddedAsset{data, length, contentType, contentEncoding, tag};
}

inline EmbeddedAsset makeCompressedTextAsset(const uint8_t* data, size_t length,
                                             const char* contentType, const char* tag = nullptr) {
  return makeEmbeddedAsset(data, length, contentType, kGzipContentEncoding, tag);
}

inline bool isCompressedAsset(const EmbeddedAsset& asset) {
  return asset.contentEncoding != nullptr && asset.contentEncoding[0] != '\0';
}

// `ifNoneMatch` is the request header: one tag or a list of them, possibly marked weak (W/"...").
inline bool browserHasAsset(const EmbeddedAsset& asset, const char* ifNoneMatch) {
  return asset.tag != nullptr && ifNoneMatch != nullptr && strstr(ifNoneMatch, asset.tag) != nullptr;
}

}  // namespace lamp::web
