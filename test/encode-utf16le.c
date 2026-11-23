#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <utf.h>

#include <json.h>

static utf16_t *
widen(const char *source) {
  size_t len = strlen(source);

  utf16_t *result = malloc((len + 1) * sizeof(utf16_t));

  for (size_t i = 0; i <= len; i++)
    result[i] = (utf16_t) source[i];

  return result;
}

int
main() {
  int e;

  json_t *value;
  e = json_decode_utf16le(widen("{ \"a\": [1, -2.5, true, false, null], \"b\": \"x\\\"\\\\\\b\\f\\n\\r\\t\\u0001\\ud83d\\ude00\" }"), -1, &value);
  assert(e == 0);

  utf16_t *encoded;
  e = json_encode_utf16le(value, &encoded);
  assert(e == 0);

  json_t *decoded;
  e = json_decode_utf16le(encoded, -1, &decoded);
  assert(e == 0);

  assert(json_equal(value, decoded));
}
