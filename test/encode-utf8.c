#include <assert.h>
#include <utf.h>

#include <json.h>

int
main() {
  int e;

  json_t *value;
  e = json_decode_utf8((utf8_t *) "{ \"a\": [1, -2.5, true, false, null], \"b\": \"x\\\"\\\\\\b\\f\\n\\r\\t\\u0001\" }", -1, &value);
  assert(e == 0);

  utf8_t *encoded;
  e = json_encode_utf8(value, &encoded);
  assert(e == 0);

  json_t *decoded;
  e = json_decode_utf8(encoded, -1, &decoded);
  assert(e == 0);

  assert(json_equal(value, decoded));
}
