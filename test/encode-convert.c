#include <assert.h>
#include <string.h>
#include <utf.h>

#include <json.h>

int
main() {
  int e;

  json_t *value;
  e = json_create_object(2, &value);
  assert(e == 0);

  json_t *string;
  e = json_create_string_utf16le((utf16_t[]){0xd83d, 0xde00, 'a', 0}, -1, &string);
  assert(e == 0);

  e = json_object_set_literal_utf8(value, (utf8_t *) "\xc3\xa9", -1, string);
  assert(e == 0);

  e = json_create_string_utf16le((utf16_t[]){0xd800, 0}, -1, &string);
  assert(e == 0);

  e = json_object_set_literal_utf8(value, (utf8_t *) "b", -1, string);
  assert(e == 0);

  utf8_t *utf8;
  e = json_encode_utf8(value, &utf8);
  assert(e == 0);

  json_t *decoded;
  e = json_decode_utf8(utf8, -1, &decoded);
  assert(e == 0);

  string = json_object_get_literal_utf8(decoded, (utf8_t *) "\xc3\xa9", -1);
  assert(string != NULL);
  assert(strcmp((char *) json_string_value_utf8(string), "\xf0\x9f\x98\x80"
                                                         "a") == 0);

  string = json_object_get_literal_utf8(decoded, (utf8_t *) "b", -1);
  assert(string != NULL);
  assert(strcmp((char *) json_string_value_utf8(string), "\xef\xbf\xbd") == 0);

  utf16_t *utf16le;
  e = json_encode_utf16le(value, &utf16le);
  assert(e == 0);

  e = json_decode_utf16le(utf16le, -1, &decoded);
  assert(e == 0);

  string = json_object_get_literal_utf16le(decoded, (utf16_t[]){0xe9, 0}, -1);
  assert(string != NULL);

  const utf16_t expected[] = {0xd83d, 0xde00, 'a', 0};
  assert(memcmp(json_string_value_utf16le(string), expected, sizeof(expected)) == 0);
}
