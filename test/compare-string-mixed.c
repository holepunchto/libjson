#include <assert.h>
#include <utf.h>

#include <json.h>

static json_t *
utf8(const char *value) {
  json_t *string;
  int e = json_create_string_utf8((const utf8_t *) value, -1, &string);
  assert(e == 0);
  return string;
}

static json_t *
utf16le(const utf16_t *value) {
  json_t *string;
  int e = json_create_string_utf16le(value, -1, &string);
  assert(e == 0);
  return string;
}

int
main() {
  json_t *a = utf8("\xc3\xa9\xf0\x9f\x98\x80");
  json_t *b = utf16le((utf16_t[]){0xe9, 0xd83d, 0xde00, 0});

  assert(json_equal(a, b));
  assert(json_compare(a, b) == 0);

  assert(!json_equal(utf8("a"), utf16le((utf16_t[]){'a', 'b', 0})));
  assert(json_compare(utf8("a"), utf16le((utf16_t[]){'a', 'b', 0})) < 0);
  assert(json_compare(utf16le((utf16_t[]){'b', 0}), utf8("a")) > 0);

  // Strings order by code point, so U+FFFD sorts before U+1F600 even though
  // its UTF-16 code unit is larger than the leading surrogate of U+1F600.
  json_t *replacement = utf16le((utf16_t[]){0xfffd, 0});
  json_t *emoji = utf16le((utf16_t[]){0xd83d, 0xde00, 0});

  assert(json_compare(replacement, emoji) < 0);
  assert(json_compare(utf8("\xef\xbf\xbd"), emoji) < 0);

  json_t *object;
  int e = json_decode_utf16le((utf16_t[]){'{', '"', 0xe9, '"', ':', '1', '}', 0}, -1, &object);
  assert(e == 0);

  json_t *value = json_object_get_literal_utf8(object, (const utf8_t *) "\xc3\xa9", -1);
  assert(value != NULL);
  assert(json_number_value(value) == 1);
}
