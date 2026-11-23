#include <assert.h>
#include <utf.h>

#include <json.h>

int
main() {
  int e;

  json_t *a, *b, *c, *d, *f;
  e = json_decode_utf8((utf8_t *) "{ \"a\": 1, \"b\": 2 }", -1, &a);
  assert(e == 0);
  e = json_decode_utf8((utf8_t *) "{ \"b\": 2, \"a\": 1 }", -1, &b);
  assert(e == 0);
  e = json_decode_utf8((utf8_t *) "{ \"a\": 1, \"b\": 3 }", -1, &c);
  assert(e == 0);
  e = json_decode_utf8((utf8_t *) "{ \"a\": 1 }", -1, &d);
  assert(e == 0);
  e = json_decode_utf8((utf8_t *) "{}", -1, &f);
  assert(e == 0);

  assert(json_equal(a, b));
  assert(!json_equal(a, c));
  assert(!json_equal(a, d));
  assert(!json_equal(d, a));
  assert(!json_equal(d, f));
}
