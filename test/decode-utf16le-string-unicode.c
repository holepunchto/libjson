#include <assert.h>
#include <string.h>
#include <utf.h>

#include <json.h>

static void
compare(const utf16_t *source, const utf16_t *expected) {
  int e;

  json_t *actual;
  e = json_decode_utf16le(source, -1, &actual);
  assert(e == 0);

  json_t *string;
  e = json_create_string_utf16le(expected, -1, &string);
  assert(e == 0);

  assert(json_compare(actual, string) == 0);
}

int
main() {
  compare((utf16_t[]){'"', 0x4e2d, 0xd83d, 0xde00, '"', 0}, (utf16_t[]){0x4e2d, 0xd83d, 0xde00, 0});

  compare((utf16_t[]){'"', '\\', 'u', '0', '0', 'e', '9', '"', 0}, (utf16_t[]){0xe9, 0});

  // UTF-16 can hold an unpaired surrogate, so it is kept rather than replaced.
  compare((utf16_t[]){'"', '\\', 'u', 'd', '8', '0', '0', 'a', '"', 0}, (utf16_t[]){0xd800, 'a', 0});
}
