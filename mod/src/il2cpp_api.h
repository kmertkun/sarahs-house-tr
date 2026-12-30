// il2cpp disa acik fonksiyonlari - GetProcAddress ile cozulur
#pragma once
#include <windows.h>
#include <stdint.h>
#include <string>
struct Il2CppClass;
struct Il2CppImage;
struct Il2CppType;
struct FieldInfo;
struct Il2CppDomain;
struct Il2CppAssembly;
struct Il2CppThread;

struct MethodInfo {
  void *methodPointer;
}; // ilk alan yeterli

struct Il2CppObject {
  Il2CppClass *klass;
  void *monitor;
};

struct Il2CppString {
  Il2CppObject o;
  int32_t len;
  wchar_t c[1];
};

struct Il2CppArray {
  Il2CppObject o;
  void *bounds;
  uintptr_t len;
  void *data[1];
};

#define IL2CPP_API(X)                                                                                                  \
  X(Il2CppDomain *, domain_get, ())                                                                                    \
  X(const Il2CppAssembly **, domain_get_assemblies, (const Il2CppDomain *, size_t *))                                  \
  X(const Il2CppImage *, assembly_get_image, (const Il2CppAssembly *))                                                 \
  X(const char *, image_get_name, (const Il2CppImage *))                                                               \
  X(size_t, image_get_class_count, (const Il2CppImage *))                                                              \
  X(Il2CppClass *, image_get_class, (const Il2CppImage *, size_t))                                                     \
  X(Il2CppThread *, thread_current, ())                                                                                \
  X(Il2CppClass *, class_from_name, (const Il2CppImage *, const char *, const char *))                                 \
  X(const char *, class_get_name, (Il2CppClass *))                                                                     \
  X(const char *, class_get_namespace, (Il2CppClass *))                                                                \
  X(Il2CppClass *, class_get_parent, (Il2CppClass *))                                                                  \
  X(Il2CppClass *, class_get_declaring_type, (Il2CppClass *))                                                          \
  X(Il2CppClass *, class_get_nested_types, (Il2CppClass *, void **))                                                   \
  X(Il2CppClass *, class_get_interfaces, (Il2CppClass *, void **))                                                     \
  X(FieldInfo *, class_get_fields, (Il2CppClass *, void **))                                                           \
  X(const MethodInfo *, class_get_methods, (Il2CppClass *, void **))                                                   \
  X(const MethodInfo *, class_get_method_from_name, (Il2CppClass *, const char *, int))                                \
  X(FieldInfo *, class_get_field_from_name, (Il2CppClass *, const char *))                                             \
  X(const Il2CppType *, class_get_type, (Il2CppClass *))                                                               \
  X(Il2CppClass *, class_from_type, (const Il2CppType *))                                                              \
  X(bool, class_is_enum, (const Il2CppClass *))                                                                        \
  X(bool, class_is_valuetype, (const Il2CppClass *))                                                                   \
  X(bool, class_is_assignable_from, (Il2CppClass *, Il2CppClass *))                                                    \
  X(int32_t, class_instance_size, (Il2CppClass *))                                                                     \
  X(int, class_get_flags, (const Il2CppClass *))                                                                       \
  X(const char *, field_get_name, (FieldInfo *))                                                                       \
  X(size_t, field_get_offset, (FieldInfo *))                                                                           \
  X(const Il2CppType *, field_get_type, (FieldInfo *))                                                                 \
  X(int, field_get_flags, (FieldInfo *))                                                                               \
  X(void, field_static_get_value, (FieldInfo *, void *))                                                               \
  X(void, field_static_set_value, (FieldInfo *, void *))                                                               \
  X(const char *, method_get_name, (const MethodInfo *))                                                               \
  X(const Il2CppType *, method_get_return_type, (const MethodInfo *))                                                  \
  X(uint32_t, method_get_param_count, (const MethodInfo *))                                                            \
  X(const Il2CppType *, method_get_param, (const MethodInfo *, uint32_t))                                              \
  X(const char *, method_get_param_name, (const MethodInfo *, uint32_t))                                               \
  X(uint32_t, method_get_flags, (const MethodInfo *, uint32_t *))                                                      \
  X(char *, type_get_name, (const Il2CppType *))                                                                       \
  X(Il2CppObject *, type_get_object, (const Il2CppType *))                                                             \
  X(void, free, (void *))                                                                                              \
  X(void *, resolve_icall, (const char *))                                                                             \
  X(void *, class_get_static_field_data, (const Il2CppClass *))                                                        \
  X(Il2CppObject *, object_new, (const Il2CppClass *))                                                                 \
  X(Il2CppClass *, object_get_class, (Il2CppObject *))                                                                 \
  X(void *, object_unbox, (Il2CppObject *))                                                                            \
  X(const MethodInfo *, object_get_virtual_method, (Il2CppObject *, const MethodInfo *))                               \
  X(Il2CppString *, string_new_utf16, (const wchar_t *, int32_t))                                                      \
  X(Il2CppArray *, array_new, (Il2CppClass *, uintptr_t))                                                              \
  X(Il2CppObject *, runtime_invoke, (const MethodInfo *, void *, void **, Il2CppObject **))                            \
  X(void, runtime_class_init, (Il2CppClass *))                                                                         \
  X(void, format_exception, (const Il2CppObject *, char *, int))                                                       \
  X(void, gc_wbarrier_set_field, (Il2CppObject *, void **, void *))                                                    \
  X(uint32_t, gchandle_new, (Il2CppObject *, bool))                                                                    \
  X(Il2CppObject *, gchandle_get_target, (uint32_t))                                                                   \
  X(void, gchandle_free, (uint32_t))

namespace il {
#define X(r, n, a) extern r(*n) a;
IL2CPP_API(X)
#undef X
bool Load(HMODULE ga);
} // namespace il
