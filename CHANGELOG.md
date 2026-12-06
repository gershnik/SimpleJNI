# Changelog
All notable changes to this project will be documented in this file.

## Unreleased

## [4.0] - 2026-12-05

This is a major release. There are quite a few changes in it, and some might break existing code.
Changes that can break previously _correct_ code are marked with "(Breaking)". Changes that can break
previously erroneous or "works-only-by-accident" code are not specifically marked.

### Native Code

* (Breaking) Type conversions from base to derived classes are no longer automatic and require an
  explicit cast. The `DEFINE_JAVA_CONVERSION` macro has been removed and replaced with `DEFINE_JAVA_BASE_DERIVED`.
  The latter only allows automatic conversions from derived to base. If you use JniGen generators,
  they will perform the change automatically. Otherwise, you will need to make a manual change.
  In both cases, you will likely need to add explicit casts if your code has been relying on unsafe
  conversions.
* (Breaking) `weak_java_ref` no longer converts to `auto_java_ref`. Obtain a local or global reference 
  first and check it for null. (The conversion could result in a crash if the object has been reclaimed by GC.)
* You can now declare Java types in any C++ namespace. Simply put macros such as `DEFINE_JAVA_TYPE`, 
  `DEFINE_ARRAY_JAVA_TYPE` and `DEFINE_JAVA_BASE_DERIVED` in the namespace of your choice.
* Fixed a small memory leak in Java exception handling code.
* Java arrays of arrays (i.e. multi-dimensional arrays) are now properly supported.
* New `jdynamic_cast` call to perform runtime type conversion.
* `java_method::call_non_virtual` now enforces the base-derived relationship between the class it is invoked on
  and the object passed in.
* `java_class<jclass>` now compiles and works.
* `java_exception::what()` is now safe to call concurrently from multiple threads.
* `java_exception::what()` no longer risks infinite recursion if its evaluation results in another internal
  `java_exception`.  
* `java_string_create` from `char16_t *` no longer crashes on `nullptr` input with zero size.
* It is no longer possible to erroneously create `java_string_access` and `java_array_access` on a 
  temporary string/array.
* It is no longer possible to erroneously call `java_string_get_region` and `java_array_get_region` 
  with a non-"borrowed" range. On the other hand, both now accept temporary "borrowed" ranges they 
  didn't before, like `std::span`.
* `java_array_access` on non-primitive arrays now allows cross-element assignment (e.g. `el[i] = el[j]`).
  This would not compile before.
* `java_array_create` now properly accepts all valid C++20 ranges. Some range types would not compile before.
* `java_array_create` now enforces that passed iterators are at least forward ones. Previously it was possible
  to pass input iterators in with bogus results.
* `java_direct_buffer::const_reference` is now actually const.
* `java_direct_buffer` indices are now actually `jlong` and not truncated to `jsize`.
* `java_direct_buffer` is now a proper C++20 borrowed range and a view.
* `java_direct_buffer` now has a default constructor.
* `java_size_to_cpp` now accepts any signed integral type including `jlong`. It no longer accepts unsigned
  types. Previously these were silently coerced with potentially very bad results.
* There is a new `size_to_java_long` conversion function to safely convert from `size_t` to `jlong` sizes.
* CMake version 3.21 or greater is now required to build the native code.
* All internal macros that are visible to user code are now prefixed with `SMJNI_` to avoid potential
  macro clashes.
* Missing spaces added to log messages for internal errors.

### Annotation processors

* (Breaking) Annotation processors have been updated to match native code. In particular, they now generate
  `DEFINE_JAVA_BASE_DERIVED` instead of `DEFINE_JAVA_CONVERSION`. Thus the generated code will not work with
  an older native library.
* (Breaking) Java/KAPT processor now generates overloaded methods for Java overloads instead of renaming them
  `method1`, `method2`, etc. This matches existing KSP processor behavior and is friendlier to C++ code.
* (Breaking) KSP processor no longer maps non-exposed types to `jobject`. This is now an error like it always
  has been on the Java/KAPT processor.
* There is a new processor parameter `smjni.jnigen.cpp.namespace` that allows you to specify what 
  namespace to put the generated C++ entities under.
* Generic type parameters with bounds are now mapped to their correct JNI type. Previously KSP mapped all 
  such parameters to `jobject`. Java/KAPT did this only when there were multiple bounds.
* KSP processor now correctly maps Kotlin's `Nothing` type to `java.lang.Void` (instead of the 
  wrong `void`).
* KSP processor now correctly handles `Array<primitive type>`. Previously these were mapped to wrong JNI types.
* KSP processor now refuses to process `suspend` Kotlin functions and value classes instead of generating
  erroneous output for them.
* Processors now gracefully handle the situation where another annotation processor generates code containing
  SimpleJNI annotations. This scenario is still not supported, but now the processors warn and do nothing
  instead of garbaging the output from the main code.
* Java/KAPT processor now produces better errors when operating on broken code with missing types.
* KSP errors now point at the declaration that caused them, and they start with a "JNIGen:" prefix.
* Improperly formatted `smjni.jnigen.expose.extra` parameters now produce errors instead of being 
  silently ignored.
* Processors now properly clean up files in nested subdirectories of their destination path.
* Updated dependencies.
* KSP code generator is now built with KSP 2.3.15.


## [3.18] - 2026-10-15

### Native Code
* JNI calls no longer rely on unspecified return values to detect Java exceptions.
  This fixes undetected exceptions from methods returning `double`/`float` on
  Android (see #5).

### Annotation processors
* Annotation processors now require at least Java 17 to run (annotations 
  themselves are still compatible with 8).
* Updated dependencies.
* KSP code generator is now built with KSP 2.3.12.

## [3.17] - 2026-05-28

### Native Code
* `java_string_create` in C++17 mode now accepts `std::basic_string_view` of compatible
  char types, not just `std::string`. (In C++20 mode it continues to accept any 
  contiguous range)
* `java_string_get_region` now supports `char16_t` destination in addition to `jchar`
* `java_string_get_region` now works with C++20 ranges as its destination. (This was
  promised in the wiki but never actually implemented).
* `java_exception::translate` now actually properly passes through `java_exception`
  itself. It was always promised on the wiki but wasn't actually implemented. If your
  code currently relies on `catch(java_exception &)` to just re-raise it, you can 
  drop that `catch` and safely rely on `java_exception::translate` of a general 
  `std::exception` to do it now.
* `java_string_access` move constructor now actually works.
* `java_direct_buffer::at()` is no longer erroneously marked noexcept.
* Comparison operators on `java_array::const_iterator` now actually work.
* Internal `va_list` handling when logging exceptions is now pedantically correct. (Unlikely
  to have been an issue anywhere.)

### Annotation processors
* KSP processor: fixed garbled generated class name for Kotlin files under certain rare conditions.
* Updated dependencies
* KSP code generator is now built with KSP 2.3.9


## [3.16] - 2026-04-27

### Annotation processors
* KSP processor no longer generates bogus native stubs for classes passed via expose.extra parameter. See [#4](https://github.com/gershnik/SimpleJNI/issues/4)
* Updated dependencies
* KSP code generator is now built with KSP 2.3.7

## [3.15] - 2025-12-07

### Annotation processors
* Updated dependencies
* KSP code generator is now built with KSP 2.3.3

## [3.14] - 2025-07-19

### Native Code
* Made CMake machinery survive (with a warning) invalid directories passed in `JNI_INCLUDE_DIRS` from outside (#3)
* Made CMake installed package not hardcode JNI headers paths used at buildtime but rather detect them in the same way
  subdirectory build does.

### Annotation processors
* Updated dependencies
* KSP code generator is now built with KSP 2.2.0-2.0.2. 

## [3.13] - 2025-05-18

### Native Code
* Added missing header when compiling with GCC is C++23 mode
* CMake minimum required version is now 3.10

### Annotation processors
* Updated dependencies
* KSP code generator is now built with KSP 2.1.21-2.0.1. This *seems*
  to work fine with older Kotlin/KSP versions but if you experience any 
  issues upgrading KSP might be necessary.

## [3.12] - 2025-02-16

### Native Code
* CMake build now support installation (`cmake --install ...`)
* Test targets are no longer part of default ('all') target
* There is a new CMake option `SMJNI_NO_TESTS` that suppresses all test related functionality

### Annotation processors
* Kotlin version required updated to 1.9.25
* KSP code generator now requires KSP version 1.9.25-1.0.20

## [3.11] - 2024-08-30

### Native Code
* `java_string_create` now has overloads that accept `char8_t *`, `(char8_t *, size_t)`, `char16_t *`, `(char16_t *, size_t)` and, under C++20, any contiguous range of these types (e.g. `std::vector`, `std::string_view`, `std::span` etc.)
* `java_string_access` is now movable
* `java_string_access` gained more vector-like methods: `cbegin`, `cend`, `rbegin`, `rend`, `crbegin`, `crend`, `data`, `empty`, `at`, `front` and `back`.   
* `java_array_access` is now properly movable
* `java_array_access::at()` is no longer erroneously marked `noexcept`
* Under C++20, `java_array_access` now properly satisfies `std::ranges::contiguous_range` concept for arrays of primitive types and `std::ranges::random_access_range` for arrays of objects.
* Various bug fixes for `java_array_access` iterator methods
* Under C++20, `java_array_create` for primitive array types now accepts any input range as source
* Under C++20, `java_array_get_region` and `java_array_get_region` now accept any contiguous ranges as source/destination

### Annotation processors
* Kotlin version required updated to 1.9.24
* KSP code generator now requires KSP version 1.9.24-1.0.20

## [3.10] - 2024-05-09

### Native Code
* `java_string_create(JNIEnv *, const char *, size_t)` exposed publicly (thank you @JonathanLennox)
* Reduced amount of allocations during exception message extraction
* Reduced amount and complexity of template instanciations during compilation
* `java_frame` is now movable
* Headers now correctly check for C++17 rather than C++14

### Annotation processors
* No changes

## [3.9] - 2024-05-03

### Native Code
* No changes
### Annotation processors
* You can now use `@CalledByNative` annotation on Java/Kotlin `enum` members. 
* Kotlin version required updated to 1.9.23
* KSP code generator now requires KSP version 1.9.23-1.0.20

## [3.8] - 2023-11-06

### Native Code
* Added missing standard library includes not implicitly included on some compilers
* Modernized CMake file somewhat
### Annotation processors
* Kotlin version required updated to 1.9.0
* KSP code generator now requires KSP version 1.9.0-1.0.13


## [3.7] - 2023-04-01

### Native Code
* No changes
### Annotation processors
* Kotlin version required updated to 1.8.0
* KSP code generator now requires KSP version 1.8.0-1.0.9

## [3.6] - 2022-05-18

### Native Code
* GCC 12 compiler is now supported

### Annotation processors
* KSP Code Generator: KSP dependency updated to 1.6.21-1.0.5  
* Samples updated with latest Android/Kotlin/Gradle dependencies


## [3.5] - 2021-10-09

First release under a new name in this repo.

### Native code

* Small bug fix to `jstatic_cast` to allow more than one DEFINE_JAVA_CONVERSION for the same type

### JniGen generator

* JniGen generator is now on Maven Central instead of a private maven repo. 
* KSP annotation processor is now available in addition to Java/KAPT one.
* Amount of Gradle code needed to integrate JniGen has been greatly reduced 
* `/samples` directory now contain updated JniGen integration samples. 

See [Integration](https://github.com/gershnik/SimpleJNI/wiki/Integrating-JniGen) doc for more details about new Maven config and KSP processor

[3.5]: https://github.com/gershnik/SimpleJNI/releases/3.5
[3.6]: https://github.com/gershnik/SimpleJNI/releases/3.6
[3.7]: https://github.com/gershnik/SimpleJNI/releases/3.7
[3.8]: https://github.com/gershnik/SimpleJNI/releases/3.8
[3.9]: https://github.com/gershnik/SimpleJNI/releases/3.9
[3.10]: https://github.com/gershnik/SimpleJNI/releases/3.10
[3.11]: https://github.com/gershnik/SimpleJNI/releases/3.11
[3.12]: https://github.com/gershnik/SimpleJNI/releases/3.12
[3.13]: https://github.com/gershnik/SimpleJNI/releases/3.13
[3.14]: https://github.com/gershnik/SimpleJNI/releases/3.14
[3.15]: https://github.com/gershnik/SimpleJNI/releases/3.15
[3.16]: https://github.com/gershnik/SimpleJNI/releases/3.16
[3.17]: https://github.com/gershnik/SimpleJNI/releases/3.17
[3.18]: https://github.com/gershnik/SimpleJNI/releases/3.18
[4.0]: https://github.com/gershnik/SimpleJNI/releases/4.0
