// Calisma aninda sinif/alan/metot dokumu
#include "common.h"
#include <stdio.h>

static std::string TN(const Il2CppType *t) {
  if (!t)
    return "?";
  char *n = il::type_get_name(t);
  std::string s = n ? n : "?";
  il::free(n);
  return s;
}

static void DumpClass(FILE *f, Il2CppClass *c) {
  std::string nm = il::class_get_name(c);
  for (Il2CppClass *d = il::class_get_declaring_type(c); d; d = il::class_get_declaring_type(d))
    nm = std::string(il::class_get_name(d)) + "/" + nm;
  Il2CppClass *p = il::class_get_parent(c);
  bool en = il::class_is_enum(c);
  fprintf(f, "\n%s %s.%s",
      en                          ? "enum"
      : il::class_is_valuetype(c) ? "struct"
                                  : "class",
      il::class_get_namespace(c), nm.c_str());
  if (p)
    fprintf(f, " : %s", TN(il::class_get_type(p)).c_str());
  void *it = nullptr;
  while (Il2CppClass *i = il::class_get_interfaces(c, &it))
    fprintf(f, ", %s", il::class_get_name(i));
  fprintf(f, "  // size %d\n", il::class_instance_size(c));
  it = nullptr;
  while (FieldInfo *x = il::class_get_fields(c, &it)) {
    int fl = il::field_get_flags(x);
    if (en && (fl & 0x40)) {
      long long v = 0;
      il::field_static_get_value(x, &v);
      fprintf(f, "  %s = %d\n", il::field_get_name(x), (int)v);
    } else
      fprintf(f, "  %s0x%X %s %s\n",
          fl & 0x40   ? "const "
          : fl & 0x10 ? "static "
                      : "",
          (unsigned)il::field_get_offset(x), TN(il::field_get_type(x)).c_str(), il::field_get_name(x));
  }
  if (en)
    return;
  uintptr_t base = (uintptr_t)GetModuleHandleW(L"GameAssembly.dll");
  it = nullptr;
  while (const MethodInfo *m = il::class_get_methods(c, &it)) {
    uint32_t fl = il::method_get_flags(m, nullptr);
    fprintf(f, "  %s%s%s %s(", fl & 0x10 ? "static " : "", fl & 0x40 ? "virtual " : "",
        TN(il::method_get_return_type(m)).c_str(), il::method_get_name(m));
    for (uint32_t i = 0, n = il::method_get_param_count(m); i < n; i++)
      fprintf(f, "%s%s %s", i ? ", " : "", TN(il::method_get_param(m, i)).c_str(), il::method_get_param_name(m, i));
    fprintf(f, ") // %llX\n", m->methodPointer ? (unsigned long long)((uintptr_t)m->methodPointer - base) : 0ull);
  }
}

static bool SafeDump(FILE *f, Il2CppClass *c) {
  __try {
    DumpClass(f, c);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

void DumpAll(const std::wstring &dir) {
  size_t n = 0;
  auto as = il::domain_get_assemblies(il::domain_get(), &n);
  for (size_t i = 0; i < n; i++) {
    const Il2CppImage *im = il::assembly_get_image(as[i]);
    std::string nm = il::image_get_name(im);
    if (nm.rfind("mscorlib", 0) == 0 || nm.rfind("System", 0) == 0 || nm.rfind("Mono.", 0) == 0)
      continue;
    FILE *f = _wfopen((dir + L"\\" + W(nm) + L".cs.txt").c_str(), L"w");
    if (!f) {
      Log("dokum yazilamadi: %s", nm.c_str());
      continue;
    }
    size_t cnt = il::image_get_class_count(im), bad = 0;
    for (size_t k = 0; k < cnt; k++)
      if (!SafeDump(f, il::image_get_class(im, k)))
        bad++;
    fclose(f);
    Log("dokum %s: %zu sinif, %zu hata", nm.c_str(), cnt, bad);
  }
}
