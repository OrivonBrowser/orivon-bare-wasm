// Parses a document and writes it back with RapidJSON, whose vector paths skip whitespace and scan strings.
#if defined(__SSE2__)
#define RAPIDJSON_SSE2
#elif defined(__ARM_NEON)
#define RAPIDJSON_NEON
#endif
#include <cstdio>
#include <string>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#include "sum.h"

int main() {
  std::string text = "{\"items\": [";
  for (int i = 0; i < 5000; i++) {
    if (i) text += ",";
    text += "\n                                    {\"id\": " + std::to_string(i) + ", \"name\": \"item number " + std::to_string(i * 7) +
            " with a long enough name to be scanned in blocks \\n \\\"quoted\\\" \\u00e9\", \"price\": " + std::to_string(i % 97) + ".25}";
  }
  text += "\n  ], \"total\": 5000}";
  rapidjson::Document document;
  if (document.Parse(text.c_str()).HasParseError()) return 1;
  double total = 0;
  size_t letters = 0;
  for (auto &item : document["items"].GetArray()) { total += item["price"].GetDouble(); letters += item["name"].GetStringLength(); }
  rapidjson::StringBuffer buffer;
  rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
  document.Accept(writer);
  printf("%zu bytes in, %u items, prices %.2f, %zu letters\n", text.size(), document["items"].Size(), total, letters);
  printf("%zu bytes out, sum %016llx\n", buffer.GetSize(), (unsigned long long)fnv(buffer.GetString(), buffer.GetSize()));
#ifdef RAPIDJSON_SSE2
  fputs("built with SSE2\n", stderr);
#endif
#ifdef RAPIDJSON_NEON
  fputs("built with NEON\n", stderr);
#endif
  return 0;
}
