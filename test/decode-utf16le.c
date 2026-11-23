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

static size_t
length(const utf16_t *s) {
  size_t len = 0;
  while (s[len] != 0)
    len++;
  return len;
}

int
main() {
  int e;

  json_t *actual;
  e = json_decode_utf16le(widen("{ \"a\": [1, -2.5e1, true, false, null], \"b\": \"x\\u00e9\\ud83d\\ude00\\\"\\n\" }\n"), -1, &actual);
  assert(e == 0);

  json_t *a = json_object_get_literal_utf16le(actual, widen("a"), -1);
  assert(a != NULL);
  assert(json_array_size(a) == 5);
  assert(json_number_value(json_array_get(a, 0)) == 1);
  assert(json_number_value(json_array_get(a, 1)) == -25);
  assert(json_boolean_value(json_array_get(a, 2)) == true);
  assert(json_boolean_value(json_array_get(a, 3)) == false);
  assert(json_is_null(json_array_get(a, 4)));

  json_t *b = json_object_get_literal_utf16le(actual, widen("b"), -1);
  assert(b != NULL);

  const utf16_t expected[] = {'x', 0xe9, 0xd83d, 0xde00, '"', '\n', 0};

  const utf16_t *value = json_string_value_utf16le(b);
  assert(length(value) == length(expected));
  assert(memcmp(value, expected, sizeof(expected)) == 0);
}
