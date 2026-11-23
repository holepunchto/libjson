#ifndef JSON_H
#define JSON_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <utf.h>

#if defined(_WIN32)
#if defined(JSON_BUILDING)
#define JSON_EXPORT __declspec(dllexport)
#elif defined(JSON_SHARED)
#define JSON_EXPORT __declspec(dllimport)
#else
#define JSON_EXPORT
#endif
#elif defined(__GNUC__)
#define JSON_EXPORT __attribute__((visibility("default")))
#else
#define JSON_EXPORT
#endif

typedef enum {
  json_null,
  json_boolean,
  json_number,
  json_string,
  json_array,
  json_object,
} json_type_t;

typedef struct json_s json_t;

JSON_EXPORT json_type_t
json_typeof(const json_t *value);

JSON_EXPORT inline bool
json_is_null(const json_t *value) {
  return json_typeof(value) == json_null;
}

JSON_EXPORT inline bool
json_is_boolean(const json_t *value) {
  return json_typeof(value) == json_boolean;
}

JSON_EXPORT inline bool
json_is_number(const json_t *value) {
  return json_typeof(value) == json_number;
}

JSON_EXPORT inline bool
json_is_string(const json_t *value) {
  return json_typeof(value) == json_string;
}

JSON_EXPORT inline bool
json_is_array(const json_t *value) {
  return json_typeof(value) == json_array;
}

JSON_EXPORT inline bool
json_is_object(const json_t *value) {
  return json_typeof(value) == json_object;
}

JSON_EXPORT bool
json_equal(const json_t *a, const json_t *b);

JSON_EXPORT int
json_compare(const json_t *a, const json_t *b);

JSON_EXPORT int
json_ref(json_t *value);

JSON_EXPORT int
json_deref(json_t *value);

JSON_EXPORT int
json_create_null(json_t **result);

JSON_EXPORT int
json_create_boolean(bool value, json_t **result);

JSON_EXPORT bool
json_boolean_value(const json_t *boolean);

JSON_EXPORT int
json_create_number(double value, json_t **result);

JSON_EXPORT double
json_number_value(const json_t *number);

JSON_EXPORT int
json_create_string_utf8(const utf8_t *value, size_t len, json_t **result);

JSON_EXPORT int
json_create_string_utf16le(const utf16_t *value, size_t len, json_t **result);

JSON_EXPORT const utf8_t *
json_string_value_utf8(const json_t *string);

JSON_EXPORT const utf16_t *
json_string_value_utf16le(const json_t *string);

JSON_EXPORT int
json_create_array(size_t len, json_t **result);

JSON_EXPORT size_t
json_array_size(const json_t *array);

JSON_EXPORT json_t *
json_array_get(const json_t *array, size_t index);

JSON_EXPORT int
json_array_set(json_t *array, size_t index, json_t *value);

JSON_EXPORT int
json_array_delete(json_t *array, size_t index);

JSON_EXPORT int
json_create_object(size_t len, json_t **result);

JSON_EXPORT size_t
json_object_size(const json_t *object);

JSON_EXPORT json_t *
json_object_get(const json_t *object, const json_t *key);

JSON_EXPORT json_t *
json_object_key(const json_t *object, size_t index);

JSON_EXPORT json_t *
json_object_value(const json_t *object, size_t index);

static inline json_t *
json_object_get_literal_utf8(const json_t *object, const utf8_t *literal, size_t len) {
  int err;

  json_t *key;
  err = json_create_string_utf8(literal, len, &key);
  if (err < 0) return NULL;

  json_t *value = json_object_get(object, key);

  json_deref(key);

  return value;
}

static inline json_t *
json_object_get_literal_utf16le(const json_t *object, const utf16_t *literal, size_t len) {
  int err;

  json_t *key;
  err = json_create_string_utf16le(literal, len, &key);
  if (err < 0) return NULL;

  json_t *value = json_object_get(object, key);

  json_deref(key);

  return value;
}

JSON_EXPORT int
json_object_set(json_t *object, json_t *key, json_t *value);

static inline int
json_object_set_literal_utf8(json_t *object, const utf8_t *literal, size_t len, json_t *value) {
  int err;

  json_t *key;
  err = json_create_string_utf8(literal, len, &key);
  if (err < 0) return -1;

  err = json_object_set(object, key, value);

  json_deref(key);

  return err;
}

static inline int
json_object_set_literal_utf16le(json_t *object, const utf16_t *literal, size_t len, json_t *value) {
  int err;

  json_t *key;
  err = json_create_string_utf16le(literal, len, &key);
  if (err < 0) return -1;

  err = json_object_set(object, key, value);

  json_deref(key);

  return err;
}

JSON_EXPORT int
json_object_delete(json_t *object, const json_t *key);

static inline int
json_object_delete_literal_utf8(json_t *object, const utf8_t *literal, size_t len) {
  int err;

  json_t *key;
  err = json_create_string_utf8(literal, len, &key);
  if (err < 0) return -1;

  err = json_object_delete(object, key);

  json_deref(key);

  return err;
}

static inline int
json_object_delete_literal_utf16le(json_t *object, const utf16_t *literal, size_t len) {
  int err;

  json_t *key;
  err = json_create_string_utf16le(literal, len, &key);
  if (err < 0) return -1;

  err = json_object_delete(object, key);

  json_deref(key);

  return err;
}

JSON_EXPORT int
json_encode_utf8(const json_t *value, utf8_t **result);

JSON_EXPORT int
json_encode_utf16le(const json_t *value, utf16_t **result);

JSON_EXPORT int
json_decode_utf8(const utf8_t *buffer, size_t len, json_t **result);

JSON_EXPORT int
json_decode_utf16le(const utf16_t *buffer, size_t len, json_t **result);

#ifdef __cplusplus
}
#endif

#endif // JSON_H
