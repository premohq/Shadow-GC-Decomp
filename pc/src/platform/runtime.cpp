// The C++ ABI support the game's own code needs on PC.
//
// The game units are compiled for i686-pc-windows-itanium (pc/cmake/flags.txt): the Itanium C++
// ABI, whose names leave out what MWCC's leave out (variable types, return types), on the
// Windows C runtime. That ABI expects a small runtime library, which the Microsoft toolchain
// does not have; this is it, compiled the same way. It provides the type_info classes the
// compiler's RTTI records point at, __dynamic_cast (the game uses dynamic_cast in about 110
// files) and the pure-virtual handler.
//
// No headers: this target does not see the Windows SDK's include paths (the game units use
// MSL's), and the C++ ones would bring the Microsoft std::type_info. The few C functions are
// declared here; the C runtime and log.cpp provide them.
typedef __PTRDIFF_TYPE__ ptrdiff_t;
#define NULL 0
extern "C" int strcmp(const char *a, const char *b);
extern "C" void *malloc(__SIZE_TYPE__ size);
extern "C" void free(void *p);
extern "C" void pc_runtime_fatal(const char *message); // log.cpp

namespace std {
// The layout the compiler builds RTTI records with, and MSL's <typeinfo> declares on PC.
class type_info {
  public:
    virtual ~type_info();
    const char *__type_name;
};
type_info::~type_info() {}
} // namespace std

namespace __cxxabiv1 {

enum TypeKind { kClass, kSingle, kMulti, kOther };

class __class_type_info : public std::type_info {
  public:
    virtual ~__class_type_info();
    virtual TypeKind kind() const { return kClass; }
};

// A class with one public, non-virtual base at offset 0.
class __si_class_type_info : public __class_type_info {
  public:
    virtual ~__si_class_type_info();
    virtual TypeKind kind() const { return kSingle; }
    const __class_type_info *__base_type;
};

struct __base_class_type_info {
    const __class_type_info *__base_type;
    long __offset_flags;
    enum { __virtual_mask = 0x1, __public_mask = 0x2, __offset_shift = 8 };
};

// Any other class with bases.
class __vmi_class_type_info : public __class_type_info {
  public:
    virtual ~__vmi_class_type_info();
    virtual TypeKind kind() const { return kMulti; }
    unsigned int __flags;
    unsigned int __base_count;
    __base_class_type_info __base_info[1];
};

class __fundamental_type_info : public std::type_info {
  public:
    virtual ~__fundamental_type_info();
};
class __pbase_type_info : public std::type_info {
  public:
    virtual ~__pbase_type_info();
    unsigned int __flags;
    const std::type_info *__pointee;
};
class __pointer_type_info : public __pbase_type_info {
  public:
    virtual ~__pointer_type_info();
};
class __function_type_info : public std::type_info {
  public:
    virtual ~__function_type_info();
};
class __enum_type_info : public std::type_info {
  public:
    virtual ~__enum_type_info();
};
class __array_type_info : public std::type_info {
  public:
    virtual ~__array_type_info();
};

__class_type_info::~__class_type_info() {}
__si_class_type_info::~__si_class_type_info() {}
__vmi_class_type_info::~__vmi_class_type_info() {}
__fundamental_type_info::~__fundamental_type_info() {}
__pbase_type_info::~__pbase_type_info() {}
__pointer_type_info::~__pointer_type_info() {}
__function_type_info::~__function_type_info() {}
__enum_type_info::~__enum_type_info() {}
__array_type_info::~__array_type_info() {}

namespace {

const char *plain_name(const std::type_info *t) {
    const char *n = t->__type_name;
    return *n == '*' ? n + 1 : n;
}

// Records for one type can exist in several objects; the names are unique.
bool same_type(const std::type_info *a, const std::type_info *b) {
    return a == b || strcmp(plain_name(a), plain_name(b)) == 0;
}

struct Search {
    const __class_type_info *dst;
    const char *hits[16];
    int count;
};

void add_hit(Search &s, const char *obj) {
    for (int i = 0; i < s.count; ++i)
        if (s.hits[i] == obj)
            return; // a virtual base reached twice
    if (s.count < 16)
        s.hits[s.count++] = obj;
}

// Every publicly reachable subobject of type s.dst in the object at obj, of type type.
void search(const __class_type_info *type, const char *obj, bool pub, Search &s) {
    if (same_type(type, s.dst)) {
        if (pub)
            add_hit(s, obj);
        return;
    }
    switch (type->kind()) {
    case kSingle:
        search(static_cast<const __si_class_type_info *>(type)->__base_type, obj, pub, s);
        break;
    case kMulti: {
        const __vmi_class_type_info *v = static_cast<const __vmi_class_type_info *>(type);
        for (unsigned int i = 0; i < v->__base_count; ++i) {
            const __base_class_type_info &b = v->__base_info[i];
            long offset = b.__offset_flags >> __base_class_type_info::__offset_shift;
            if (b.__offset_flags & __base_class_type_info::__virtual_mask) {
                const char *vtable = *(const char *const *)obj;
                offset = *(const long *)(vtable + offset);
            }
            search(b.__base_type, obj + offset, pub && (b.__offset_flags & __base_class_type_info::__public_mask), s);
        }
        break;
    }
    default:
        break;
    }
}

} // namespace

} // namespace __cxxabiv1

using namespace __cxxabiv1;

// dynamic_cast<T *>(p) for a polymorphic p: the dst_type subobject of p's complete object, if
// there is exactly one that is public (src2dst, when >= 0, is where the static type sits in the
// destination type, which picks between several).
extern "C" void *__dynamic_cast(const void *static_ptr, const __class_type_info *static_type,
                                const __class_type_info *dst_type, ptrdiff_t src2dst) {
    (void)static_type;
    if (static_ptr == NULL)
        return NULL;
    const void *const *vptr = *(const void *const *const *)static_ptr;
    const ptrdiff_t offset_to_top = ((const ptrdiff_t *)vptr)[-2];
    const __class_type_info *dynamic_type = (const __class_type_info *)vptr[-1];
    const char *object = (const char *)static_ptr + offset_to_top;
    if (same_type(dynamic_type, dst_type))
        return (void *)object;
    Search s;
    s.dst = dst_type;
    s.count = 0;
    search(dynamic_type, object, true, s);
    if (s.count == 1)
        return (void *)s.hits[0];
    if (s.count > 1 && src2dst >= 0) {
        const char *guess = (const char *)static_ptr - src2dst;
        for (int i = 0; i < s.count; ++i)
            if (s.hits[i] == guess)
                return (void *)guess;
    }
    return NULL;
}

extern "C" void __cxa_pure_virtual() {
    pc_runtime_fatal("pure virtual function called");
}

extern "C" void __cxa_deleted_virtual() {
    pc_runtime_fatal("deleted virtual function called");
}

extern "C" void __cxa_bad_cast() {
    pc_runtime_fatal("dynamic_cast to a reference failed");
}

extern "C" void __cxa_bad_typeid() {
    pc_runtime_fatal("typeid of a null pointer");
}

// The global allocation functions. On the GameCube they are MSL's (Runtime, operator new over
// malloc); the game's own heaps override them per class. The sized forms are what a C++14
// compiler calls when it knows the size.
void *operator new(__SIZE_TYPE__ size) {
    void *p = malloc(size ? size : 1);
    if (p == NULL)
        pc_runtime_fatal("out of memory");
    return p;
}
void *operator new[](__SIZE_TYPE__ size) {
    return operator new(size);
}
void operator delete(void *p) noexcept {
    free(p);
}
void operator delete[](void *p) noexcept {
    free(p);
}
void operator delete(void *p, __SIZE_TYPE__) noexcept {
    free(p);
}
void operator delete[](void *p, __SIZE_TYPE__) noexcept {
    free(p);
}
