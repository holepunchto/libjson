#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <utf.h>

#include "../include/json.h"

#ifndef thread_local
#ifdef _WIN32
#define thread_local __declspec(thread)
#else
#define thread_local _Thread_local
#endif
#endif

#define json_to(t, value) (assert(value->type == json_##t), (json_##t##_t *) value)

typedef enum {
  json_string_utf8,
  json_string_utf16le,
} json_encoding_t;

typedef struct json_null_s json_null_t;
typedef struct json_boolean_s json_boolean_t;
typedef struct json_number_s json_number_t;
typedef struct json_string_s json_string_t;
typedef struct json_array_s json_array_t;
typedef struct json_property_s json_property_t;
typedef struct json_object_s json_object_t;
typedef struct json_encoder_s json_encoder_t;
typedef struct json_decoder_s json_decoder_t;

struct json_s {
  json_type_t type;
};

struct json_null_s {
  json_type_t type;
};

struct json_boolean_s {
  json_type_t type;
  const bool value;
};

struct json_number_s {
  json_type_t type;
  int refs;
  double value;
};

struct json_string_s {
  json_type_t type;
  int refs;
  json_encoding_t encoding;
  union {
    utf8_t *utf8;
    utf16_t *utf16le;
    void *data;
  } value;
};

struct json_array_s {
  json_type_t type;
  int refs;
  size_t len;
  json_t *values[];
};

struct json_property_s {
  json_t *key;
  json_t *value;
};

struct json_object_s {
  json_type_t type;
  int refs;
  size_t len;
  json_property_t properties[];
};

struct json_encoder_s {
  json_encoding_t encoding;
  union {
    utf8_t *utf8;
    utf16_t *utf16le;
    void *data;
  } value;
  size_t len;
  size_t capacity;
};

struct json_decoder_s {
  json_encoding_t encoding;
  union {
    const utf8_t *utf8;
    const utf16_t *utf16le;
  } buffer;
  size_t offset;
  size_t len;
};

json_type_t
json_typeof(const json_t *value) {
  return value->type;
}

extern bool
json_is_null(const json_t *value);

extern bool
json_is_boolean(const json_t *value);

extern bool
json_is_number(const json_t *value);

extern bool
json_is_string(const json_t *value);

extern bool
json_is_array(const json_t *value);

extern bool
json_is_object(const json_t *value);

static inline bool
json__equal_boolean(const json_boolean_t *a, const json_boolean_t *b) {
  return a->value == b->value;
}

static inline bool
json__equal_number(const json_number_t *a, const json_number_t *b) {
  return a->value == b->value;
}

static inline size_t
json__utf16_length(const utf16_t *s) {
  size_t len = 0;
  while (s[len] != 0)
    len++;
  return len;
}

static inline utf32_t
json__read_code_utf8(const utf8_t *data, size_t len, size_t *i) {
  utf32_t code = data[(*i)++];

  if (code < 0x80) return code;

  size_t n;

  if ((code & 0xe0) == 0xc0) n = 1, code &= 0x1f;
  else if ((code & 0xf0) == 0xe0) n = 2, code &= 0x0f;
  else if ((code & 0xf8) == 0xf0) n = 3, code &= 0x07;
  else return 0xfffd;

  while (n-- > 0) {
    if (*i >= len || (data[*i] & 0xc0) != 0x80) return 0xfffd;

    code = (code << 6) | (data[(*i)++] & 0x3f);
  }

  return code;
}

static inline utf32_t
json__read_code_utf16le(const utf16_t *data, size_t len, size_t *i) {
  utf32_t code = data[(*i)++];

  if (code >= 0xd800 && code <= 0xdbff && *i < len && data[*i] >= 0xdc00 && data[*i] <= 0xdfff) {
    code = 0x10000 + ((code - 0xd800) << 10) + (data[(*i)++] - 0xdc00);
  }

  return code;
}

static inline size_t
json__string_length(const json_string_t *string) {
  if (string->encoding == json_string_utf8) return strlen((char *) string->value.utf8);

  return json__utf16_length(string->value.utf16le);
}

static inline utf32_t
json__string_read_code(const json_string_t *string, size_t len, size_t *i) {
  if (string->encoding == json_string_utf8) return json__read_code_utf8(string->value.utf8, len, i);

  return json__read_code_utf16le(string->value.utf16le, len, i);
}

static inline utf32_t
json__string_read_unit(const json_string_t *string, size_t *i) {
  if (string->encoding == json_string_utf8) return string->value.utf8[(*i)++];

  return string->value.utf16le[(*i)++];
}

// Surrogates encode code points above U+FFFF, so they must sort after the code
// units U+E000 to U+FFFF for code unit order to match code point order.
static inline utf32_t
json__utf16_code_point_order(utf16_t unit) {
  if (unit >= 0xe000) return unit - 0x800;
  if (unit >= 0xd800) return unit + 0x2000;
  return unit;
}

static inline int
json__compare_utf16(const utf16_t *a, const utf16_t *b) {
  while (*a != 0 && *a == *b)
    a++, b++;

  utf32_t x = json__utf16_code_point_order(*a);
  utf32_t y = json__utf16_code_point_order(*b);

  return x < y ? -1 : x > y ? 1
                            : 0;
}

static inline int
json__compare_string(const json_string_t *a, const json_string_t *b) {
  if (a->encoding == b->encoding) {
    if (a->encoding == json_string_utf8) return strcmp((char *) a->value.utf8, (char *) b->value.utf8);

    return json__compare_utf16(a->value.utf16le, b->value.utf16le);
  }

  size_t a_len = json__string_length(a), b_len = json__string_length(b);

  size_t i = 0, j = 0;

  while (i < a_len && j < b_len) {
    utf32_t x = json__string_read_code(a, a_len, &i);
    utf32_t y = json__string_read_code(b, b_len, &j);

    if (x != y) return x < y ? -1 : 1;
  }

  return i < a_len ? 1 : j < b_len ? -1
                                   : 0;
}

static inline bool
json__equal_string(const json_string_t *a, const json_string_t *b) {
  return json__compare_string(a, b) == 0;
}

static inline bool
json__equal_array(const json_array_t *a, const json_array_t *b) {
  if (a->len != b->len) return false;

  for (size_t i = 0, n = a->len; i < n; i++) {
    if (!json_equal(a->values[i], b->values[i])) return false;
  }

  return true;
}

static inline bool
json__property_matches(const json_property_t *property, const json_t *key) {
  return property->key->type != json_null && json__equal_string(json_to(string, property->key), json_to(string, key));
}

static inline const json_property_t *
json__find_property(const json_object_t *object, const json_t *key) {
  for (size_t i = 0, n = object->len; i < n; i++) {
    const json_property_t *property = &object->properties[i];

    if (json__property_matches(property, key)) return property;
  }

  return NULL;
}

static inline size_t
json__count_properties(const json_object_t *object) {
  size_t count = 0;

  for (size_t i = 0, n = object->len; i < n; i++) {
    if (object->properties[i].key->type != json_null) count++;
  }

  return count;
}

static inline bool
json__equal_object(const json_object_t *a, const json_object_t *b) {
  if (json__count_properties(a) != json__count_properties(b)) return false;

  for (size_t i = 0, n = a->len; i < n; i++) {
    const json_property_t *property = &a->properties[i];

    if (property->key->type == json_null) continue;

    const json_property_t *other = json__find_property(b, property->key);

    if (other == NULL || !json_equal(property->value, other->value)) return false;
  }

  return true;
}

bool
json_equal(const json_t *a, const json_t *b) {
  if (a->type != b->type) return false;

  switch (a->type) {
  case json_null:
  default:
    return true;

  case json_boolean:
    return json__equal_boolean(json_to(boolean, a), json_to(boolean, b));

  case json_number:
    return json__equal_number(json_to(number, a), json_to(number, b));

  case json_string:
    return json__equal_string(json_to(string, a), json_to(string, b));

  case json_array:
    return json__equal_array(json_to(array, a), json_to(array, b));

  case json_object:
    return json__equal_object(json_to(object, a), json_to(object, b));
  }
}

static inline int
json__compare_boolean(const json_boolean_t *a, const json_boolean_t *b) {
  return a->value < b->value ? -1 : a->value > b->value ? 1
                                                        : 0;
}

static inline int
json__compare_number(const json_number_t *a, const json_number_t *b) {
  return a->value < b->value ? -1 : a->value > b->value ? 1
                                                        : 0;
}

static inline int
json__compare_array(const json_array_t *a, const json_array_t *b) {
  for (size_t i = 0, n = a->len < b->len ? a->len : b->len; i < n; i++) {
    int result = json_compare(a->values[i], b->values[i]);

    if (result != 0) return result;
  }

  return a->len < b->len ? -1 : a->len > b->len ? 1
                                                : 0;
}

// Finds the property with the smallest key that sorts after `previous`, or
// the smallest key overall if `previous` is NULL. Walking an object this way
// visits its properties in key order without allocating.
static inline const json_property_t *
json__next_property(const json_object_t *object, const json_property_t *previous) {
  const json_property_t *next = NULL;

  for (size_t i = 0, n = object->len; i < n; i++) {
    const json_property_t *property = &object->properties[i];

    if (property->key->type == json_null) continue;

    if (previous && json_compare(property->key, previous->key) <= 0) continue;

    if (next == NULL || json_compare(property->key, next->key) < 0) next = property;
  }

  return next;
}

static inline int
json__compare_object(const json_object_t *a, const json_object_t *b) {
  const json_property_t *pa = json__next_property(a, NULL);
  const json_property_t *pb = json__next_property(b, NULL);

  while (pa && pb) {
    int result = json_compare(pa->key, pb->key);
    if (result != 0) return result;

    result = json_compare(pa->value, pb->value);
    if (result != 0) return result;

    pa = json__next_property(a, pa);
    pb = json__next_property(b, pb);
  }

  return pa ? 1 : pb ? -1
                     : 0;
}

int
json_compare(const json_t *a, const json_t *b) {
  if (a->type != b->type) {
    return a->type < b->type ? -1 : a->type > b->type ? 1
                                                      : 0;
  }

  switch (a->type) {
  case json_null:
  default:
    return 0;

  case json_boolean:
    return json__compare_boolean(json_to(boolean, a), json_to(boolean, b));

  case json_number:
    return json__compare_number(json_to(number, a), json_to(number, b));

  case json_string:
    return json__compare_string(json_to(string, a), json_to(string, b));

  case json_array:
    return json__compare_array(json_to(array, a), json_to(array, b));

  case json_object:
    return json__compare_object(json_to(object, a), json_to(object, b));
  }
}

static inline void
json__free_array(json_array_t *array) {
  for (size_t i = 0, n = array->len; i < n; i++) {
    json_deref(array->values[i]);
  }
}

static inline void
json__free_object(json_object_t *object) {
  for (size_t i = 0, n = object->len; i < n; i++) {
    json_property_t *property = &object->properties[i];

    json_deref(property->key);
    json_deref(property->value);
  }
}

static inline void
json__free(json_t *value) {
  switch (value->type) {
  case json_null:
  case json_boolean:
  case json_number:
  case json_string:
  default:
    break;

  case json_array:
    json__free_array(json_to(array, value));
    break;

  case json_object:
    json__free_object(json_to(object, value));
    break;
  }

  free(value);
}

int
json_ref(json_t *value) {
  switch (value->type) {
  case json_null:
  case json_boolean:
  default:
    return 1; // Always has a singleton reference

  case json_number:
    return ++json_to(number, value)->refs;

  case json_string:
    return ++json_to(string, value)->refs;

  case json_array:
    return ++json_to(array, value)->refs;

  case json_object:
    return ++json_to(object, value)->refs;
  }
}

int
json_deref(json_t *value) {
  int *refsp = NULL;

  switch (value->type) {
  case json_null:
  case json_boolean:
  default:
    return 1; // Always has a singleton reference

  case json_number:
    refsp = &json_to(number, value)->refs;
    break;

  case json_string:
    refsp = &json_to(string, value)->refs;
    break;

  case json_array:
    refsp = &json_to(array, value)->refs;
    break;

  case json_object:
    refsp = &json_to(object, value)->refs;
    break;
  }

  int refs = *refsp;
  if (refs >= 1) *refsp = --refs;
  if (refs == 0) json__free(value);

  return refs;
}

static const json_null_t json__null = {
  .type = json_null,
};

int
json_create_null(json_t **result) {
  *result = (json_t *) &json__null;

  return 0;
}

static const json_boolean_t json__true = {
  .type = json_boolean,
  .value = true,
};

static const json_boolean_t json__false = {
  .type = json_boolean,
  .value = false,
};

int
json_create_boolean(bool value, json_t **result) {
  *result = value ? (json_t *) &json__true : (json_t *) &json__false;

  return 0;
}

bool
json_boolean_value(const json_t *boolean) {
  return json_to(boolean, boolean)->value;
}

int
json_create_number(double value, json_t **result) {
  json_number_t *num = malloc(sizeof(json_number_t));

  if (num == NULL) return -1;

  num->type = json_number;
  num->refs = 1;
  num->value = value;

  *result = (json_t *) num;

  return 0;
}

double
json_number_value(const json_t *number) {
  return json_to(number, number)->value;
}

int
json_create_string_utf8(const utf8_t *value, size_t len, json_t **result) {
  if (len == (size_t) -1) len = strlen((char *) value);

  json_string_t *str = malloc(sizeof(json_string_t) + (len + 1) * sizeof(utf8_t));

  if (str == NULL) return -1;

  void *data = ((char *) str) + sizeof(json_string_t);

  str->type = json_string;
  str->refs = 1;
  str->encoding = json_string_utf8;
  str->value.utf8 = data;
  str->value.utf8[len] = '\0';

  memcpy(str->value.utf8, value, len * sizeof(utf8_t));

  *result = (json_t *) str;

  return 0;
}

int
json_create_string_utf16le(const utf16_t *value, size_t len, json_t **result) {
  if (len == (size_t) -1) len = json__utf16_length(value);

  json_string_t *str = malloc(sizeof(json_string_t) + (len + 1) * sizeof(utf16_t));

  if (str == NULL) return -1;

  void *data = ((char *) str) + sizeof(json_string_t);

  str->type = json_string;
  str->refs = 1;
  str->encoding = json_string_utf16le;
  str->value.utf16le = data;
  str->value.utf16le[len] = 0;

  memcpy(str->value.utf8, value, len * sizeof(utf16_t));

  *result = (json_t *) str;

  return 0;
}

const utf8_t *
json_string_value_utf8(const json_t *string) {
  return json_to(string, string)->value.utf8;
}

const utf16_t *
json_string_value_utf16le(const json_t *string) {
  return json_to(string, string)->value.utf16le;
}

int
json_create_array(size_t len, json_t **result) {
  json_array_t *arr = malloc(sizeof(json_array_t) + len * sizeof(json_t *));

  if (arr == NULL) return -1;

  arr->type = json_array;
  arr->refs = 1;
  arr->len = len;

  for (size_t i = 0, n = arr->len; i < n; i++) {
    arr->values[i] = (json_t *) &json__null;
  }

  *result = (json_t *) arr;

  return 0;
}

size_t
json_array_size(const json_t *array) {
  return json_to(array, array)->len;
}

json_t *
json_array_get(const json_t *array, size_t index) {
  json_array_t *arr = json_to(array, array);

  if (index >= arr->len) return NULL;

  json_t *value = arr->values[index];

  json_ref(value);

  return value;
}

int
json_array_set(json_t *array, size_t index, json_t *value) {
  json_array_t *arr = json_to(array, array);

  if (index >= arr->len) return -1;

  json_ref(value);
  json_deref(arr->values[index]);

  arr->values[index] = value;

  return 0;
}

int
json_array_delete(json_t *array, size_t index) {
  json_array_t *arr = json_to(array, array);

  if (index >= arr->len) return -1;

  json_deref(arr->values[index]);

  arr->values[index] = (json_t *) &json__null;

  return 0;
}

int
json_create_object(size_t len, json_t **result) {
  json_object_t *obj = malloc(sizeof(json_object_t) + len * sizeof(json_property_t));

  if (obj == NULL) return -1;

  obj->type = json_object;
  obj->refs = 1;
  obj->len = len;

  for (size_t i = 0, n = obj->len; i < n; i++) {
    obj->properties[i] = (json_property_t){
      .key = (json_t *) &json__null,
      .value = (json_t *) &json__null,
    };
  }

  *result = (json_t *) obj;

  return 0;
}

size_t
json_object_size(const json_t *object) {
  return json_to(object, object)->len;
}

json_t *
json_object_get(const json_t *object, const json_t *key) {
  json_object_t *obj = json_to(object, object);

  assert(key->type == json_string);

  for (size_t i = 0, n = obj->len; i < n; i++) {
    json_property_t *property = &obj->properties[i];

    if (json__property_matches(property, key)) {
      json_t *value = property->value;

      json_ref(value);

      return value;
    }
  }

  return NULL;
}

static inline void
json__property_set(json_property_t *property, json_t *key, json_t *value) {
  json_ref(key);
  json_ref(value);
  json_deref(property->key);
  json_deref(property->value);

  property->key = key;
  property->value = value;
}

json_t *
json_object_key(const json_t *object, size_t index) {
  const json_object_t *obj = json_to(object, object);

  if (index >= obj->len) return NULL;

  json_t *key = obj->properties[index].key;

  return key->type == json_null ? NULL : key;
}

json_t *
json_object_value(const json_t *object, size_t index) {
  const json_object_t *obj = json_to(object, object);

  if (index >= obj->len) return NULL;

  if (obj->properties[index].key->type == json_null) return NULL;

  return obj->properties[index].value;
}

int
json_object_set(json_t *object, json_t *key, json_t *value) {
  json_object_t *obj = json_to(object, object);

  assert(key->type == json_string);

  json_property_t *available = NULL;

  for (size_t i = 0, n = obj->len; i < n; i++) {
    json_property_t *property = &obj->properties[i];

    if (property->key->type == json_null) {
      if (available == NULL) available = property;
      continue;
    }

    if (json__property_matches(property, key)) {
      json__property_set(property, key, value);
      return 0;
    }
  }

  if (available == NULL) return -1;

  json__property_set(available, key, value);
  return 0;
}

static inline void
json__property_delete(json_property_t *property) {
  json_deref(property->key);
  json_deref(property->value);

  property->key = property->value = (json_t *) &json__null;
}

int
json_object_delete(json_t *object, const json_t *key) {
  json_object_t *obj = json_to(object, object);

  assert(key->type == json_string);

  for (size_t i = 0, n = obj->len; i < n; i++) {
    json_property_t *property = &obj->properties[i];

    if (json__property_matches(property, key)) {
      json__property_delete(property);
      return 0;
    }
  }

  return -1;
}

static inline size_t
json__write_unit(json_encoding_t encoding, void *data, size_t i, utf32_t unit) {
  if (data == NULL) return 1;

  if (encoding == json_string_utf8) ((utf8_t *) data)[i] = (utf8_t) unit;
  else ((utf16_t *) data)[i] = (utf16_t) unit;

  return 1;
}

// Writes `code` to `data` in `encoding` and returns the number of code units it
// takes, or only measures it when `data` is NULL.
static inline size_t
json__write_code(json_encoding_t encoding, void *data, size_t i, utf32_t code) {
  if (encoding == json_string_utf8) {
    // A surrogate that pairs with nothing has no scalar value, and UTF-8 holds
    // scalar values only.
    if (code >= 0xd800 && code <= 0xdfff) code = 0xfffd;

    if (data == NULL) return utf8_length_from_utf32(&code, 1);

    return utf32_convert_to_utf8(&code, 1, &((utf8_t *) data)[i]);
  }

  if (code < 0x10000) return json__write_unit(encoding, data, i, code);

  code -= 0x10000;

  json__write_unit(encoding, data, i, 0xd800 + (code >> 10));
  json__write_unit(encoding, data, i + 1, 0xdc00 + (code & 0x3ff));

  return 2;
}

static inline size_t
json__encoding_unit_size(json_encoding_t encoding) {
  return encoding == json_string_utf8 ? sizeof(utf8_t) : sizeof(utf16_t);
}

static inline int
json__encoder_ensure_capacity(json_encoder_t *enc, size_t len) {
  size_t capacity = enc->capacity;

  if (enc->len + len <= capacity) return 0;

  while (enc->len + len > capacity) {
    if (capacity) capacity *= 2;
    else capacity = 16;
  }

  // The extra unit leaves room for the terminating null.
  void *value = realloc(enc->value.data, (capacity + 1) * json__encoding_unit_size(enc->encoding));

  if (value == NULL) return -1;

  enc->value.data = value;
  enc->capacity = capacity;

  return 0;
}

static inline void
json__encoder_put(json_encoder_t *enc, utf32_t unit) {
  if (enc->encoding == json_string_utf8) enc->value.utf8[enc->len++] = (utf8_t) unit;
  else enc->value.utf16le[enc->len++] = (utf16_t) unit;
}

static inline int
json__encoder_append_unit(json_encoder_t *enc, utf32_t unit) {
  int err;

  err = json__encoder_ensure_capacity(enc, 1);
  if (err < 0) return err;

  json__encoder_put(enc, unit);

  return 0;
}

static inline int
json__encoder_append_code(json_encoder_t *enc, utf32_t code) {
  int err;

  err = json__encoder_ensure_capacity(enc, 4);
  if (err < 0) return err;

  enc->len += json__write_code(enc->encoding, enc->value.data, enc->len, code);

  return 0;
}

static inline int
json__encoder_append_ascii(json_encoder_t *enc, const char *value, size_t len) {
  int err;

  err = json__encoder_ensure_capacity(enc, len);
  if (err < 0) return err;

  for (size_t i = 0; i < len; i++) {
    json__encoder_put(enc, (utf8_t) value[i]);
  }

  return 0;
}

static inline int
json__encode(const json_t *value, json_encoder_t *enc);

static inline int
json__encode_null(json_encoder_t *enc) {
  return json__encoder_append_ascii(enc, "null", 4);
}

static inline int
json__encode_boolean(const json_boolean_t *boolean, json_encoder_t *enc) {
  if (boolean->value) return json__encoder_append_ascii(enc, "true", 4);

  return json__encoder_append_ascii(enc, "false", 5);
}

static inline int
json__encode_number(const json_number_t *number, json_encoder_t *enc) {
  char value[32];

  int len = snprintf(value, sizeof(value), "%.17g", number->value);
  if (len < 0) return len;

  return json__encoder_append_ascii(enc, value, len);
}

static inline int
json__encode_escape(utf32_t c, json_encoder_t *enc) {
  switch (c) {
  case '"':
    return json__encoder_append_ascii(enc, "\\\"", 2);
  case '\\':
    return json__encoder_append_ascii(enc, "\\\\", 2);
  case '\b':
    return json__encoder_append_ascii(enc, "\\b", 2);
  case '\f':
    return json__encoder_append_ascii(enc, "\\f", 2);
  case '\n':
    return json__encoder_append_ascii(enc, "\\n", 2);
  case '\r':
    return json__encoder_append_ascii(enc, "\\r", 2);
  case '\t':
    return json__encoder_append_ascii(enc, "\\t", 2);
  default: {
    char escaped[7];

    int len = snprintf(escaped, sizeof(escaped), "\\u%04x", c);
    if (len < 0) return len;

    return json__encoder_append_ascii(enc, escaped, len);
  }
  }
}

static inline int
json__encode_string(const json_string_t *string, json_encoder_t *enc) {
  int err;

  size_t len = json__string_length(string);

  err = json__encoder_append_unit(enc, '"');
  if (err < 0) return err;

  bool same = string->encoding == enc->encoding;

  for (size_t i = 0; i < len;) {
    utf32_t c = same ? json__string_read_unit(string, &i) : json__string_read_code(string, len, &i);

    if (c < 32 || c == '"' || c == '\\') err = json__encode_escape(c, enc);
    else if (same) err = json__encoder_append_unit(enc, c);
    else err = json__encoder_append_code(enc, c);

    if (err < 0) return err;
  }

  return json__encoder_append_unit(enc, '"');
}

static inline int
json__encode_array(const json_array_t *array, json_encoder_t *enc) {
  int err;

  err = json__encoder_append_unit(enc, '[');
  if (err < 0) return err;

  for (size_t i = 0, n = array->len; i < n; i++) {
    if (i > 0) {
      err = json__encoder_append_unit(enc, ',');
      if (err < 0) return err;
    }

    err = json__encode(array->values[i], enc);
    if (err < 0) return err;
  }

  return json__encoder_append_unit(enc, ']');
}

static inline int
json__encode_object(const json_object_t *object, json_encoder_t *enc) {
  int err;

  err = json__encoder_append_unit(enc, '{');
  if (err < 0) return err;

  bool first = true;

  for (size_t i = 0, n = object->len; i < n; i++) {
    const json_property_t *property = &object->properties[i];

    if (property->key->type == json_null) continue;

    if (first) first = false;
    else {
      err = json__encoder_append_unit(enc, ',');
      if (err < 0) return err;
    }

    err = json__encode_string(json_to(string, property->key), enc);
    if (err < 0) return err;

    err = json__encoder_append_unit(enc, ':');
    if (err < 0) return err;

    err = json__encode(property->value, enc);
    if (err < 0) return err;
  }

  return json__encoder_append_unit(enc, '}');
}

static inline int
json__encode(const json_t *value, json_encoder_t *enc) {
  switch (value->type) {
  case json_null:
  default:
    return json__encode_null(enc);

  case json_boolean:
    return json__encode_boolean(json_to(boolean, value), enc);

  case json_number:
    return json__encode_number(json_to(number, value), enc);

  case json_string:
    return json__encode_string(json_to(string, value), enc);

  case json_array:
    return json__encode_array(json_to(array, value), enc);

  case json_object:
    return json__encode_object(json_to(object, value), enc);
  }
}

static inline int
json__encode_document(const json_t *value, json_encoding_t encoding, void **result) {
  int err;

  json_encoder_t enc = {
    .encoding = encoding,
    .value.data = NULL,
    .len = 0,
    .capacity = 0,
  };

  err = json__encode(value, &enc);

  if (err < 0) {
    free(enc.value.data);

    return -1;
  }

  json__encoder_put(&enc, 0);

  void *data = realloc(enc.value.data, enc.len * json__encoding_unit_size(encoding));

  *result = data ? data : enc.value.data;

  return 0;
}

int
json_encode_utf8(const json_t *value, utf8_t **result) {
  return json__encode_document(value, json_string_utf8, (void **) result);
}

int
json_encode_utf16le(const json_t *value, utf16_t **result) {
  return json__encode_document(value, json_string_utf16le, (void **) result);
}

static inline bool
json__decoder_ended(const json_decoder_t *dec) {
  return dec->offset >= dec->len;
}

static inline size_t
json__decoder_remaining(const json_decoder_t *dec) {
  return dec->len - dec->offset;
}

static inline utf32_t
json__decoder_at(const json_decoder_t *dec, size_t offset) {
  if (dec->encoding == json_string_utf8) return dec->buffer.utf8[offset];

  return dec->buffer.utf16le[offset];
}

static inline utf32_t
json__decoder_peek(const json_decoder_t *dec, size_t i) {
  return json__decoder_at(dec, dec->offset + i);
}

static inline utf32_t
json__decoder_next(json_decoder_t *dec) {
  utf32_t c = json__decoder_peek(dec, 0);

  dec->offset++;

  return c;
}

static inline bool
json__decoder_consume_literal(json_decoder_t *dec, const char *literal) {
  size_t len = strlen(literal);

  if (json__decoder_remaining(dec) < len) return false;

  for (size_t i = 0; i < len; i++) {
    if (json__decoder_peek(dec, i) != (utf32_t) literal[i]) return false;
  }

  dec->offset += len;

  return true;
}

static inline void
json__decoder_skip_whitespace(json_decoder_t *dec) {
  while (!json__decoder_ended(dec)) {
    utf32_t c = json__decoder_peek(dec, 0);

    if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;

    dec->offset++;
  }
}

static inline void
json__decoder_skip_digits(json_decoder_t *dec) {
  while (!json__decoder_ended(dec)) {
    utf32_t c = json__decoder_peek(dec, 0);

    if (c < '0' || c > '9') break;

    dec->offset++;
  }
}

static inline bool
json__decoder_skip_if(json_decoder_t *dec, char a, char b) {
  if (json__decoder_ended(dec)) return false;

  utf32_t c = json__decoder_peek(dec, 0);

  if (c != (utf32_t) a && c != (utf32_t) b) return false;

  dec->offset++;

  return true;
}

static inline int
json__decode(json_decoder_t *dec, json_t **result);

static inline int
json__decode_number(json_decoder_t *dec, json_t **result) {
  size_t start = dec->offset;

  json__decoder_skip_if(dec, '-', '-');

  if (!json__decoder_skip_if(dec, '0', '0')) json__decoder_skip_digits(dec);

  if (json__decoder_skip_if(dec, '.', '.')) json__decoder_skip_digits(dec);

  if (json__decoder_skip_if(dec, 'e', 'E')) {
    json__decoder_skip_if(dec, '+', '-');
    json__decoder_skip_digits(dec);
  }

  size_t len = dec->offset - start;

  if (len == 0 || len > 64) return -1;

  if (result == NULL) return 0;

  char value[65];
  value[len] = '\0';

  for (size_t i = 0; i < len; i++) {
    value[i] = (char) json__decoder_at(dec, start + i);
  }

  json_number_t *num = malloc(sizeof(json_number_t));

  if (num == NULL) return -1;

  num->type = json_number;
  num->refs = 1;
  num->value = strtod(value, NULL);

  *result = (json_t *) num;

  return 0;
}

static inline int
json__decode_hex(json_decoder_t *dec, utf32_t *result) {
  if (json__decoder_remaining(dec) < 4) return -1;

  utf32_t code = 0;

  for (int i = 0; i < 4; i++) {
    utf32_t c = json__decoder_next(dec);

    code <<= 4;

    if (c >= '0' && c <= '9') code |= c - '0';
    else if (c >= 'a' && c <= 'f') code |= c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') code |= c - 'A' + 10;
    else return -1;
  }

  *result = code;

  return 0;
}

static inline int
json__decode_escape(json_decoder_t *dec, utf32_t *result) {
  int err;

  utf32_t code;
  err = json__decode_hex(dec, &code);
  if (err < 0) return err;

  if (code >= 0xd800 && code <= 0xdbff && json__decoder_remaining(dec) >= 6 && json__decoder_peek(dec, 0) == '\\' && json__decoder_peek(dec, 1) == 'u') {
    size_t offset = dec->offset;

    dec->offset += 2;

    utf32_t low;
    err = json__decode_hex(dec, &low);

    if (err == 0 && low >= 0xdc00 && low <= 0xdfff) {
      code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
    } else {
      dec->offset = offset;
    }
  }

  *result = code;

  return 0;
}

// Reads the string at the decoder's position and writes it to `data`, or only
// measures it when `data` is NULL.
static inline int
json__decode_string_into(json_decoder_t *dec, void *data, size_t *len) {
  int err;

  dec->offset++;

  size_t i = 0;

  while (true) {
    if (json__decoder_ended(dec)) return -1;

    utf32_t c = json__decoder_next(dec);

    if (c == '"') break;

    if (c != '\\') {
      i += json__write_unit(dec->encoding, data, i, c);
      continue;
    }

    if (json__decoder_ended(dec)) return -1;

    c = json__decoder_next(dec);

    switch (c) {
    case '"':
    case '\\':
    case '/':
      break;
    case 'b':
      c = '\b';
      break;
    case 'f':
      c = '\f';
      break;
    case 'n':
      c = '\n';
      break;
    case 'r':
      c = '\r';
      break;
    case 't':
      c = '\t';
      break;
    case 'u':
      err = json__decode_escape(dec, &c);
      if (err < 0) return err;

      i += json__write_code(dec->encoding, data, i, c);
      continue;
    default:
      return -1;
    }

    i += json__write_unit(dec->encoding, data, i, c);
  }

  *len = i;

  return 0;
}

static inline int
json__decode_string(json_decoder_t *dec, json_t **result) {
  int err;

  size_t start = dec->offset;

  size_t len;
  err = json__decode_string_into(dec, NULL, &len);
  if (err < 0) return err;

  if (result == NULL) return 0;

  json_string_t *str = malloc(sizeof(json_string_t) + (len + 1) * json__encoding_unit_size(dec->encoding));

  if (str == NULL) return -1;

  str->type = json_string;
  str->refs = 1;
  str->encoding = dec->encoding;
  str->value.data = ((char *) str) + sizeof(json_string_t);

  json__write_unit(str->encoding, str->value.data, len, 0);

  dec->offset = start;

  json__decode_string_into(dec, str->value.data, &len);

  *result = (json_t *) str;

  return 0;
}

static inline int
json__decode_array(json_decoder_t *dec, json_t **result) {
  int err;

  size_t start = ++dec->offset;

  size_t len = 0;

  while (true) {
    json__decoder_skip_whitespace(dec);

    if (json__decoder_ended(dec)) return -1;

    if (json__decoder_peek(dec, 0) == ']') {
      dec->offset++;
      break;
    }

    err = json__decode(dec, NULL);
    if (err < 0) return err;

    len++;

    json__decoder_skip_whitespace(dec);

    if (json__decoder_ended(dec)) return -1;

    utf32_t c = json__decoder_next(dec);

    if (c == ']') break;
    else if (c != ',') return -1;
  }

  if (result == NULL) return 0;

  json_array_t *arr = malloc(sizeof(json_array_t) + len * sizeof(json_t *));

  if (arr == NULL) return -1;

  arr->type = json_array;
  arr->refs = 1;
  arr->len = len;

  dec->offset = start;

  for (size_t i = 0; i < len; i++) {
    json__decoder_skip_whitespace(dec);

    json__decode(dec, &arr->values[i]);

    json__decoder_skip_whitespace(dec);

    dec->offset++;
  }

  if (len == 0) {
    json__decoder_skip_whitespace(dec);

    dec->offset++;
  }

  *result = (json_t *) arr;

  return 0;
}

static inline int
json__decode_object(json_decoder_t *dec, json_t **result) {
  int err;

  size_t start = ++dec->offset;

  size_t len = 0;

  while (true) {
    json__decoder_skip_whitespace(dec);

    if (json__decoder_ended(dec)) return -1;

    utf32_t c = json__decoder_peek(dec, 0);

    if (c == '}') {
      dec->offset++;
      break;
    }

    if (c != '"') return -1;

    err = json__decode_string(dec, NULL);
    if (err < 0) return err;

    json__decoder_skip_whitespace(dec);

    if (json__decoder_ended(dec)) return -1;

    if (json__decoder_next(dec) != ':') return -1;

    err = json__decode(dec, NULL);
    if (err < 0) return err;

    len++;

    json__decoder_skip_whitespace(dec);

    if (json__decoder_ended(dec)) return -1;

    c = json__decoder_next(dec);

    if (c == '}') break;
    else if (c != ',') return -1;
  }

  if (result == NULL) return 0;

  json_object_t *obj = malloc(sizeof(json_object_t) + len * sizeof(json_property_t));

  if (obj == NULL) return -1;

  obj->type = json_object;
  obj->refs = 1;
  obj->len = len;

  dec->offset = start;

  for (size_t i = 0; i < len; i++) {
    json_property_t *property = &obj->properties[i];

    json__decoder_skip_whitespace(dec);

    json__decode_string(dec, &property->key);

    json__decoder_skip_whitespace(dec);

    dec->offset++;

    json__decode(dec, &property->value);

    json__decoder_skip_whitespace(dec);

    dec->offset++;
  }

  if (len == 0) {
    json__decoder_skip_whitespace(dec);

    dec->offset++;
  }

  *result = (json_t *) obj;

  return 0;
}

static inline int
json__decode(json_decoder_t *dec, json_t **result) {
  json__decoder_skip_whitespace(dec);

  if (json__decoder_ended(dec)) return -1;

  if (json__decoder_consume_literal(dec, "true")) {
    if (result) *result = (json_t *) &json__true;

    return 0;
  }

  if (json__decoder_consume_literal(dec, "false")) {
    if (result) *result = (json_t *) &json__false;

    return 0;
  }

  if (json__decoder_consume_literal(dec, "null")) {
    if (result) *result = (json_t *) &json__null;

    return 0;
  }

  switch (json__decoder_peek(dec, 0)) {
  case '"':
    return json__decode_string(dec, result);

  case '[':
    return json__decode_array(dec, result);

  case '{':
    return json__decode_object(dec, result);

  default:
    return json__decode_number(dec, result);
  }
}

static inline int
json__decode_document(json_decoder_t *dec, json_t **result) {
  int err;

  json_t *value;
  err = json__decode(dec, &value);
  if (err < 0) return err;

  json__decoder_skip_whitespace(dec);

  if (!json__decoder_ended(dec)) {
    json_deref(value);

    return -1;
  }

  *result = value;

  return 0;
}

int
json_decode_utf8(const utf8_t *buffer, size_t len, json_t **result) {
  if (len == (size_t) -1) len = strlen((char *) buffer);

  json_decoder_t dec = {
    .encoding = json_string_utf8,
    .buffer.utf8 = buffer,
    .offset = 0,
    .len = len,
  };

  return json__decode_document(&dec, result);
}

int
json_decode_utf16le(const utf16_t *buffer, size_t len, json_t **result) {
  if (len == (size_t) -1) len = json__utf16_length(buffer);

  json_decoder_t dec = {
    .encoding = json_string_utf16le,
    .buffer.utf16le = buffer,
    .offset = 0,
    .len = len,
  };

  return json__decode_document(&dec, result);
}
