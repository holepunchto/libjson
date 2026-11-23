#include <assert.h>
#include <utf.h>

#include <json.h>

int
main() {
  int e;

  const utf16_t ab[] = {'a', 'b', 0};
  const utf16_t ac[] = {'a', 'c', 0};
  const utf16_t a[] = {'a', 0};

  json_t *x, *y, *z, *w;
  e = json_create_string_utf16le(ab, -1, &x);
  assert(e == 0);
  e = json_create_string_utf16le(ab, -1, &y);
  assert(e == 0);
  e = json_create_string_utf16le(ac, -1, &z);
  assert(e == 0);
  e = json_create_string_utf16le(a, -1, &w);
  assert(e == 0);

  assert(json_equal(x, y));
  assert(!json_equal(x, z));
  assert(!json_equal(x, w));

  assert(json_compare(x, y) == 0);
  assert(json_compare(x, z) < 0);
  assert(json_compare(z, x) > 0);
  assert(json_compare(w, x) < 0);
}
