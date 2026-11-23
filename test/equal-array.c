#include <assert.h>
#include <utf.h>

#include <json.h>

int
main() {
  int e;

  json_t *a, *b, *c;
  e = json_decode_utf8((utf8_t *) "[1, 2]", -1, &a);
  assert(e == 0);
  e = json_decode_utf8((utf8_t *) "[1, 2]", -1, &b);
  assert(e == 0);
  e = json_decode_utf8((utf8_t *) "[1, 3]", -1, &c);
  assert(e == 0);

  json_t *d, *f;
  e = json_decode_utf8((utf8_t *) "[1]", -1, &d);
  assert(e == 0);
  e = json_decode_utf8((utf8_t *) "[2, 3]", -1, &f);
  assert(e == 0);

  assert(json_equal(a, b));
  assert(!json_equal(a, c));
  assert(!json_equal(d, f));
}
