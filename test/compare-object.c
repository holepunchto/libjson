#include <assert.h>
#include <utf.h>

#include <json.h>

int
main() {
  int e;

  json_t *a, *b, *c, *d;
  e = json_decode_utf8((utf8_t *) "{ \"a\": 1, \"b\": 2 }", -1, &a);
  assert(e == 0);
  e = json_decode_utf8((utf8_t *) "{ \"b\": 2, \"a\": 1 }", -1, &b);
  assert(e == 0);
  e = json_decode_utf8((utf8_t *) "{ \"a\": 1, \"b\": 3 }", -1, &c);
  assert(e == 0);
  e = json_decode_utf8((utf8_t *) "{ \"a\": 1 }", -1, &d);
  assert(e == 0);

  assert(json_compare(a, b) == 0);
  assert(json_compare(a, c) < 0);
  assert(json_compare(c, a) > 0);
  assert(json_compare(d, a) < 0);
  assert(json_compare(a, d) > 0);
}
