/*
 Copyright 2021 SimpleJNI Contributors

 Incorporates work covered by the following copyright
 Copyright 2019 SmJNI Contributors

 Licensed under the Apache License, Version 2.0 (the "License");
 you may not use this file except in compliance with the License.
 You may obtain a copy of the License at

     http://www.apache.org/licenses/LICENSE-2.0

 Unless required by applicable law or agreed to in writing, software
 distributed under the License is distributed on an "AS IS" BASIS,
 WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 See the License for the specific language governing permissions and
 limitations under the License.
*/

#include <smjni/smjni.h>

#include <doctest.h>

#include "test_util.h"

#include <thread>
#include <vector>
#include <algorithm>
#include <iterator>
#if __cpp_lib_ranges >= 201911L
    #include <ranges>
#endif

using namespace smjni;

namespace conversion_checks
{
    // jstatic_cast<Dest>(Src) is well-formed
    template<class Dest, class Src, class = void>
    constexpr bool can_jstatic_cast = false;
    template<class Dest, class Src>
    constexpr bool can_jstatic_cast<Dest, Src, std::void_t<decltype(jstatic_cast<Dest>(std::declval<Src>()))>> = true;

    template<class To, class From>
    constexpr bool implicit = std::is_convertible_v<From, To>;
    template<class To, class From>
    constexpr bool explicit_only = std::is_constructible_v<To, From> && !std::is_convertible_v<From, To>;
    template<class To, class From>
    constexpr bool impossible = !std::is_constructible_v<To, From>;

    // lvalue (copy) and rvalue (move) source
    template<class To, class From>
    constexpr bool implicit_both = implicit<To, const From &> && implicit<To, From>;
    template<class To, class From>
    constexpr bool explicit_only_both = explicit_only<To, const From &> && explicit_only<To, From>;
    template<class To, class From>
    constexpr bool impossible_both = impossible<To, const From &> && impossible<To, From>;

    //
    // Raw pointers, no library involvement
    //
    static_assert(implicit<jobject, jDerived>);         // real C++ inheritance from _jobject
    static_assert(impossible<jBase, jDerived>);         // declared relation is not C++ inheritance
    static_assert(impossible<jDerived, jobject>);

    //
    // jstatic_cast: raw pointers only, either direction of a known relation
    //
    static_assert(can_jstatic_cast<jDerived, jDerived>);
    static_assert(can_jstatic_cast<jBase, jDerived>);    // declared up
    static_assert(can_jstatic_cast<jDerived, jBase>);    // declared down
    static_assert(can_jstatic_cast<jobject, jDerived>);  // up to Object
    static_assert(can_jstatic_cast<jDerived, jobject>);  // down from Object
    static_assert(can_jstatic_cast<jstring, jobject>);
    static_assert(!can_jstatic_cast<jstring, jDerived>); // unrelated
    static_assert(!can_jstatic_cast<jDerived, jstring>);
    static_assert(!can_jstatic_cast<jDerived, local_java_ref<jBase>>); // refs use constructors

    //
    // Raw pointer -> auto_java_ref (the only ref kind that accepts raw pointers)
    //
    static_assert(implicit<auto_java_ref<jDerived>, jDerived>);
    static_assert(implicit<auto_java_ref<jBase>, jDerived>);
    static_assert(implicit<auto_java_ref<jobject>, jDerived>);
    static_assert(explicit_only<auto_java_ref<jDerived>, jBase>);
    static_assert(explicit_only<auto_java_ref<jDerived>, jobject>);
    static_assert(impossible<auto_java_ref<jDerived>, jstring>);
    static_assert(std::is_assignable_v<auto_java_ref<jBase> &, jDerived>);
    static_assert(!std::is_assignable_v<auto_java_ref<jDerived> &, jBase>);
    static_assert(!std::is_assignable_v<auto_java_ref<jDerived> &, jobject>);

    //
    // Owning refs never accept raw pointers (nullptr only)
    //
    template<template<class> class Ref>
    constexpr bool no_raw()
    {
        static_assert(impossible<Ref<jDerived>, jDerived>);
        static_assert(impossible<Ref<jBase>, jDerived>);
        static_assert(impossible<Ref<jDerived>, jBase>);
        static_assert(impossible<Ref<jDerived>, jobject>);
        static_assert(implicit<Ref<jDerived>, std::nullptr_t>);
        return true;
    }
    static_assert(no_raw<local_java_ref>());
    static_assert(no_raw<global_java_ref>());
    static_assert(no_raw<weak_java_ref>());

    //
    // Ref -> ref, every combination of reference kinds
    //
    template<template<class> class To, template<class> class From>
    constexpr bool ref_to_ref()
    {
        static_assert(implicit_both<To<jDerived>, From<jDerived>>);        // same type
        static_assert(implicit_both<To<jBase>, From<jDerived>>);           // declared up
        static_assert(implicit_both<To<jobject>, From<jDerived>>);         // up to Object
        static_assert(explicit_only_both<To<jDerived>, From<jBase>>);      // declared down
        static_assert(explicit_only_both<To<jDerived>, From<jobject>>);    // down from Object
        static_assert(impossible_both<To<jDerived>, From<jstring>>);       // unrelated
        static_assert(impossible_both<To<jstring>, From<jDerived>>);

        // assignment never downcasts
        static_assert(std::is_assignable_v<To<jBase> &, const From<jDerived> &>);
        static_assert(std::is_assignable_v<To<jBase> &, From<jDerived>>);
        static_assert(!std::is_assignable_v<To<jDerived> &, const From<jBase> &>);
        static_assert(!std::is_assignable_v<To<jDerived> &, From<jBase>>);
        static_assert(!std::is_assignable_v<To<jDerived> &, const From<jobject> &>);
        static_assert(!std::is_assignable_v<To<jDerived> &, From<jstring>>);
        return true;
    }
    template<template<class> class From>
    constexpr bool ref_from()
    {
        return ref_to_ref<auto_java_ref, From>() && ref_to_ref<local_java_ref, From>() &&
               ref_to_ref<global_java_ref, From>() && ref_to_ref<weak_java_ref, From>();
    }
    static_assert(ref_from<auto_java_ref>());
    static_assert(ref_from<local_java_ref>());
    static_assert(ref_from<global_java_ref>());
    static_assert(ref_to_ref<local_java_ref, weak_java_ref>() && ref_to_ref<global_java_ref, weak_java_ref>() &&
                  ref_to_ref<weak_java_ref, weak_java_ref>());

    //
    // Weak -> auto is forbidden: it would pass a jweak off as a strong reference
    //
    static_assert(impossible_both<auto_java_ref<jDerived>, weak_java_ref<jDerived>>);
    static_assert(impossible_both<auto_java_ref<jBase>, weak_java_ref<jDerived>>);
    static_assert(impossible_both<auto_java_ref<jobject>, weak_java_ref<jDerived>>);
    static_assert(impossible_both<auto_java_ref<jDerived>, weak_java_ref<jBase>>);
    static_assert(impossible_both<auto_java_ref<jDerived>, weak_java_ref<jobject>>);
    static_assert(!std::is_assignable_v<auto_java_ref<jDerived> &, const weak_java_ref<jDerived> &>);
    static_assert(!std::is_assignable_v<auto_java_ref<jDerived> &, weak_java_ref<jDerived>>);
    static_assert(!std::is_assignable_v<auto_java_ref<jBase> &, const weak_java_ref<jDerived> &>);
    static_assert(!std::is_assignable_v<auto_java_ref<jBase> &, weak_java_ref<jDerived>>);

    //
    // Built-in JNI hierarchy (arrays)
    //
    static_assert(implicit_both<local_java_ref<jobject>, local_java_ref<jintArray>>);
    static_assert(explicit_only_both<local_java_ref<jintArray>, local_java_ref<jobject>>);
    static_assert(impossible_both<local_java_ref<jintArray>, local_java_ref<jlongArray>>);
    static_assert(implicit_both<local_java_ref<jobjectArray>, local_java_ref<jstringArray>>);
    static_assert(explicit_only_both<local_java_ref<jstringArray>, local_java_ref<jobjectArray>>);
}

TEST_SUITE_BEGIN("integration");

TEST_CASE( "testCallingNativeMethod" )
{
    JNIEnv * env = jni_provider::get_jni();
    CHECK(java_classes::get<TestSimpleJNI>().testCallingNativeMethod(env) == java_true);
}

jboolean JNICALL TestSimpleJNI::nativeMethodImplementation(JNIEnv * env, jclass, jboolean bl, jbyte b, jchar c, jshort s, jint i, jlong l, jfloat f, jdouble d, jstring str,
                                     jbooleanArray bla, jbyteArray ba, jcharArray ca, jshortArray sa, jintArray ia, jlongArray la, jfloatArray fa, jdoubleArray da, jstringArray stra)
{
    NATIVE_PROLOG
        CHECK(bl);
        CHECK(42 == b);
        CHECK(u'q' == c);
        CHECK(17 == s);
        CHECK(64 == i);
        CHECK(59 == l);
        CHECK(0.42f == f);
        CHECK(0.756 == d);

        auto cppstr = java_string_to_cpp(env, str);
        CHECK("hello👶🏻" == cppstr);

        {
            java_array_access access(env, bla);
            auto expected = { java_true, java_false };
            CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end()));
        }

        {
            java_array_access access(env, ba);
            auto expected = { 3, 4 };
            CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end()));
        }

        {
            java_array_access access(env, ca);
            auto expected = { u'm', u'p' };
            CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end()));
        }

        {
            java_array_access access(env, sa);
            auto expected = { 9, 10 };
            CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end()));
        }

        {
            java_array_access access(env, ia);
            auto expected = { 545, 212 };
            CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end()));
        }

        {
            java_array_access access(env, la);
            auto expected = { -1, -3 };
            CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end()));
        }

        {
            java_array_access access(env, fa);
            auto expected = { 0.1f, 0.2f };
            CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end()));
        }

        {
            java_array_access access(env, da);
            auto expected = { 0.25, 0.26 };
            CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end()));
        }

        {
            java_array_access access(env, stra);
            auto expected = { "abc" , "xyz" };
            CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end(),
                                   [env] (const auto & lhs, const auto & rhs) {
                return rhs == java_string_to_cpp(env, local_java_ref<jstring>(lhs));
            }));
        }

        return java_true;

    NATIVE_EPILOG
    return java_false;
}

static void doTestCallingJava()
{
    JNIEnv * env = jni_provider::get_jni();
    auto derived_class = java_classes::get<Derived>();
    auto base_class = java_classes::get<Base>();

    auto derived = derived_class.ctor(env, 42);

    CHECK(42 == base_class.get_value(env, derived));
    base_class.set_value(env, derived, -42);
    CHECK(-42 == base_class.get_value(env, derived));

    CHECK(15 == base_class.get_staticValue(env));
    base_class.set_staticValue(env, -15);
    CHECK(-15 == base_class.get_staticValue(env));
    base_class.set_staticValue(env, 15);

    CHECK(74 == base_class.staticMethod(env, 74));

    CHECK(5 == base_class.instanceMethod(env, derived, 3));

    CHECK(4 == base_class.instanceMethod(env, derived, base_class, 3));

    auto en = java_classes::get<AnEnum>();
    CHECK(0 == en.foo(env, en.get_FIRST(env)));
}

TEST_CASE( "testCallingJava" )
{
    doTestCallingJava();
    
    std::thread anotherThread(doTestCallingJava);
    
    anotherThread.join();
}

namespace
{
    // java_class<jclass> must be instantiable: its static and instance bind_native
    // overloads would otherwise collide
    class ClassOfClass : public java_runtime::simple_java_class<jclass>
    {
    public:
        ClassOfClass(JNIEnv * env):
            simple_java_class(env),
            getName(env, *this, "getName")
        {}

        const java_method<jstring, jclass> getName;
    };

    jstring JNICALL staticNativeOfClass(JNIEnv *, jclass, jint)
        { return nullptr; }

    // bind_native must still accept only the exact self type for instance natives
    template<class Func, class = void>
    constexpr bool can_bind_native = false;
    template<class Func>
    constexpr bool can_bind_native<Func, std::void_t<decltype(java_class<jBase>::bind_native("x", std::declval<Func>()))>> = true;

    static_assert(can_bind_native<void (JNICALL *)(JNIEnv *, jBase, jint)>);
    static_assert(can_bind_native<void (JNICALL *)(JNIEnv *, jclass, jint)>);
    static_assert(!can_bind_native<void (JNICALL *)(JNIEnv *, jobject, jint)>);
    static_assert(!can_bind_native<void (JNICALL *)(JNIEnv *, jDerived, jint)>);
}

TEST_CASE( "testClassOfClass" )
{
    JNIEnv * env = jni_provider::get_jni();

    ClassOfClass cls(env);

    auto name = cls.getName(env, java_runtime::get_class<jstring>(env));
    CHECK(java_string_to_cpp(env, name) == "java.lang.String");

    // the static overload of bind_native must still be available
    JNINativeMethod method = ClassOfClass::bind_native("foo", staticNativeOfClass);
    CHECK(std::string(method.name) == "foo");
    CHECK(std::string(method.signature) == "(I)Ljava/lang/String;");
    CHECK((void *)method.fnPtr == (void *)staticNativeOfClass);
}


TEST_CASE( "testPrimitiveArray" )
{
    JNIEnv * env = jni_provider::get_jni();
    CHECK_NOTHROW(java_classes::get<TestSimpleJNI>().testPrimitiveArray(env));
}

jcharArray JNICALL TestSimpleJNI::doTestPrimitiveArray(JNIEnv * env, jclass, jintArray array)
{
    NATIVE_PROLOG

        {
            java_array_access access(env, array);
            CHECK(5 == access.size());
            auto expected = {1, 2, 3, 4, 5};
            CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end()));

            access[1] = 72; //this should be aborted
        }
        {
            java_array_access access(env, array);
            auto expected = {1, 2, 3, 4, 5};
            CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end()));

            std::reverse(access.begin(), access.end());
            access.commit(false);

            CHECK(access.begin() != nullptr);

            access.commit();
            CHECK(access.begin() == nullptr);
        }
        {
            java_array_access<jbyteArray> access(env, nullptr);
            CHECK(0 == access.size());
            CHECK(access.begin() == access.end());
        }

        std::vector<jchar> res = {u'a', u'b'};
        auto ret = java_array_create<jchar>(env, res.begin(), res.end());
        return ret.release();
    NATIVE_EPILOG
    return nullptr;
}

TEST_CASE( "testObjectArray" )
{
    JNIEnv * env = jni_provider::get_jni();
    CHECK_NOTHROW(java_classes::get<TestSimpleJNI>().testObjectArray(env));
}

jstringArray JNICALL TestSimpleJNI::doTestObjectArray(JNIEnv * env, jclass, jstringArray array)
{
    NATIVE_PROLOG

       java_array_access access(env, array);
       CHECK(5 == access.size());
       auto expected = {"a", "b", "c", "d", "e"};
       CHECK(std::equal(access.begin(), access.end(), expected.begin(), expected.end(),
                               [env] (const auto & lhs, const auto & rhs) {
            return rhs == java_string_to_cpp(env, local_java_ref<jstring>(lhs));
        }));

       std::reverse(access.begin(), access.end());
       auto string_class = java_class<jstring>(env, [] (JNIEnv * env) { return java_runtime::get_class<jstring>(env); });
       auto ret = java_array_create(env, string_class, 2, java_string_create(env, "a"));

       return ret.release();

    NATIVE_EPILOG
    return nullptr;
}

TEST_CASE( "testPrimitiveArrayOfArrays" )
{
    JNIEnv * env = jni_provider::get_jni();
    CHECK_NOTHROW(java_classes::get<TestSimpleJNI>().testPrimitiveArrayOfArrays(env));
}

jcharArrayArray JNICALL TestSimpleJNI::doTestPrimitiveArrayOfArrays(JNIEnv * env, jclass, jintArrayArray array)
{
    NATIVE_PROLOG

        java_array_access access(env, array);
        CHECK(3 == access.size());
        for(local_java_ref<jintArray> item: access) {
            java_array_access item_access(env, item);
            std::reverse(item_access.begin(), item_access.end());
            item_access.commit(true);
        }
        std::reverse(access.begin(), access.end());

        auto chararr_class = java_class<jcharArray>(env, [] (JNIEnv * env) { return java_runtime::get_class<jcharArray>(env); });
        
        auto ret = java_array_create<jcharArray>(env, chararr_class, 2);
        java_array_access ret_access(env, ret);
        std::vector<jchar> res = {u'a', u'b'};
        ret_access[0] = java_array_create<jchar>(env, res.begin(), res.begin() + 1);
        ret_access[1] = java_array_create<jchar>(env, res.begin() + 1, res.end());

        return ret.release();

    NATIVE_EPILOG
    return nullptr;
}

TEST_CASE( "testDirectBuffer" )
{
    JNIEnv * env = jni_provider::get_jni();
    CHECK_NOTHROW(java_classes::get<TestSimpleJNI>().testDirectBuffer(env));
}

jByteBuffer JNICALL TestSimpleJNI::doTestDirectBuffer(JNIEnv * env, jclass, jByteBuffer buffer)
{
    NATIVE_PROLOG

        java_direct_buffer<uint8_t> buf(env, buffer);
        auto expected = {1, 2, 3, 4, 5};
        CHECK(5 == buf.size());
        for(int i = 0; i < 5; ++i)
            CHECK(i + 1 == buf[i]);
        CHECK(std::equal(buf.begin(), buf.end(), expected.begin(), expected.end()));
        std::reverse(buf.begin(), buf.end());

        static uint8_t bytes[] = { 1, 2 }; //this must exist forever
        java_direct_buffer<uint8_t> ret(bytes, size_to_java_long(std::size(bytes)));
        return ret.to_java(env).release();

    NATIVE_EPILOG
    return nullptr;
}

#if __cpp_lib_ranges >= 201911L
    static_assert(std::ranges::contiguous_range<java_direct_buffer<jint>>);
    static_assert(std::ranges::borrowed_range<java_direct_buffer<jint>>);
    static_assert(std::ranges::view<java_direct_buffer<jint>>);
#endif

TEST_CASE( "testDirectBufferDefault" )
{
    java_direct_buffer<jint> buf;
    CHECK(buf.empty());
    CHECK(0 == buf.size());
    CHECK(!buf.data());
    CHECK(buf.begin() == buf.end());
}

#if __cpp_lib_ranges >= 201911L

TEST_CASE( "testDirectBufferRanges" )
{
    jint ints[] = { 1, 2, 3, 4 };
    auto make = [&]() { return java_direct_buffer<jint>(ints, size_to_java_long(std::size(ints))); };

    //borrowed: algorithms on a temporary return real iterators rather than std::ranges::dangling
    auto it = std::ranges::find(make(), 3);
    static_assert(std::is_same_v<decltype(it), jint *>);
    CHECK(ints + 2 == it);

    //view: a temporary is used directly rather than wrapped in an owning view
    auto dropped = std::views::drop(make(), 1);
    static_assert(std::is_same_v<decltype(dropped), std::ranges::drop_view<java_direct_buffer<jint>>>);
    CHECK(std::ranges::equal(dropped, std::vector<jint>{2, 3, 4}));

    std::vector<jint> res;
    std::ranges::copy(make() | std::views::reverse | std::views::take(2), std::back_inserter(res));
    CHECK(res == std::vector<jint>{4, 3});
}

#endif

TEST_CASE( "testDirectBufferOfInts" )
{
    JNIEnv * env = jni_provider::get_jni();
    CHECK_NOTHROW(java_classes::get<TestSimpleJNI>().testDirectBufferOfInts(env));
}

jByteBuffer JNICALL TestSimpleJNI::doTestDirectBufferOfInts(JNIEnv * env, jclass, jByteBuffer buffer)
{
    NATIVE_PROLOG

        //capacity is 14 bytes: the trailing 2 bytes are not part of the view
        java_direct_buffer<jint> buf(env, buffer);
        auto expected = {1, 2, 3};
        CHECK(3 == buf.size());
        CHECK(std::equal(buf.begin(), buf.end(), expected.begin(), expected.end()));
        CHECK(1 == buf.front());
        CHECK(3 == buf.back());
        CHECK(3 == buf.at(2));
        CHECK_THROWS_AS(buf.at(3), std::out_of_range);
        std::reverse(buf.begin(), buf.end());

        static jint ints[] = { 10, 11 }; //this must exist forever
        java_direct_buffer<jint> ret(ints, size_to_java_long(std::size(ints)));
        auto ret_java = ret.to_java(env);

        java_direct_buffer<jint> round_trip(env, ret_java);
        CHECK(ints == round_trip.data());
        CHECK(2 == round_trip.size());

        return ret_java.release();

    NATIVE_EPILOG
    return nullptr;
}

TEST_CASE( "testExceptionFromJava" ) 
{
    JNIEnv * env = jni_provider::get_jni();
    CHECK_THROWS_WITH_AS(java_classes::get<TestSimpleJNI>().testExceptionFromJava(env), 
                "smjni::java_exception: java.lang.RuntimeException: hello world", smjni::java_exception);
}

TEST_CASE( "testExceptionPassthrough" ) 
{
    JNIEnv * env = jni_provider::get_jni();
    java_classes::get<TestSimpleJNI>().testExceptionPassthrough(env);
}

void JNICALL TestSimpleJNI::doTestExceptionPassthrough(JNIEnv * env, jclass) 
{
    NATIVE_PROLOG
        java_classes::get<TestSimpleJNI>().testExceptionFromJava(env);
    NATIVE_EPILOG
}

TEST_CASE( "testFloatExceptionReturn" )
{
    JNIEnv * env = jni_provider::get_jni();
    CHECK_THROWS_WITH((java_classes::get<TestSimpleJNI>().testFloatExceptionReturn(env)), "smjni::java_exception: java.lang.RuntimeException: not a double");
}


static bool same_object(JNIEnv * env, jobject lhs, jobject rhs)
{
    return env->IsSameObject(lhs, rhs) == JNI_TRUE;
}

template<template<class> class Ref>
static void exercise_move_conversions(JNIEnv * env, const local_java_ref<jDerived> & derived)
{
    Ref<jDerived> source = derived;
    jobject handle = source.c_ptr();

    Ref<jBase> base = std::move(source);              // implicit up, move
    REQUIRE(!source);
    REQUIRE(jobject(base.c_ptr()) == handle);

    Ref<jDerived> back(std::move(base));              // explicit down, move
    REQUIRE(!base);
    REQUIRE(jobject(back.c_ptr()) == handle);

    Ref<jobject> obj = std::move(back);               // implicit up to Object, move
    REQUIRE(!back);
    REQUIRE(jobject(obj.c_ptr()) == handle);

    Ref<jDerived> from_obj(std::move(obj));           // explicit down from Object, move
    REQUIRE(!obj);
    REQUIRE(jobject(from_obj.c_ptr()) == handle);
    REQUIRE(same_object(env, from_obj.c_ptr(), derived.c_ptr()));
}

TEST_CASE( "conversions" )
{
    JNIEnv * env = jni_provider::get_jni();

    local_java_ref<jDerived> derived = java_classes::get<Derived>().ctor(env, 42);
    REQUIRE(derived);

    SUBCASE("raw pointers")
    {
        jDerived raw_derived = derived.c_ptr();

        jBase raw_base = jstatic_cast<jBase>(raw_derived);
        REQUIRE(same_object(env, raw_base, raw_derived));
        jobject raw_obj = jstatic_cast<jobject>(raw_derived);
        REQUIRE(same_object(env, raw_obj, raw_derived));

        REQUIRE(same_object(env, jstatic_cast<jDerived>(raw_base), raw_derived));
        REQUIRE(same_object(env, jstatic_cast<jDerived>(raw_obj), raw_derived));

        auto_java_ref<jBase> auto_base = raw_derived;            // raw -> auto, implicit up
        REQUIRE(same_object(env, auto_base.c_ptr(), raw_derived));
        auto_java_ref<jDerived> auto_derived(raw_base);          // raw -> auto, explicit down
        REQUIRE(same_object(env, auto_derived.c_ptr(), raw_derived));
        auto_java_ref<jDerived> auto_from_obj(raw_obj);          // raw -> auto, explicit down from Object
        REQUIRE(same_object(env, auto_from_obj.c_ptr(), raw_derived));
    }

    SUBCASE("copy, same reference kind")
    {
        local_java_ref<jBase> base = derived;                    // implicit up
        REQUIRE(same_object(env, base.c_ptr(), derived.c_ptr()));
        local_java_ref<jobject> obj = derived;                   // implicit up to Object
        REQUIRE(same_object(env, obj.c_ptr(), derived.c_ptr()));

        local_java_ref<jDerived> from_base(base);                // explicit down
        REQUIRE(same_object(env, from_base.c_ptr(), derived.c_ptr()));
        REQUIRE(base);                                           // source intact
        local_java_ref<jDerived> from_obj(obj);                  // explicit down from Object
        REQUIRE(same_object(env, from_obj.c_ptr(), derived.c_ptr()));
        REQUIRE(obj);
    }

    SUBCASE("copy, across reference kinds")
    {
        global_java_ref<jBase> global_base = derived;            // local -> global, up
        REQUIRE(same_object(env, global_base.c_ptr(), derived.c_ptr()));
        local_java_ref<jDerived> local_from_global(global_base); // global -> local, down
        REQUIRE(same_object(env, local_from_global.c_ptr(), derived.c_ptr()));
        global_java_ref<jDerived> global_from_global(global_base); // global -> global, down
        REQUIRE(same_object(env, global_from_global.c_ptr(), derived.c_ptr()));

        weak_java_ref<jBase> weak_base = derived;                // local -> weak, up
        REQUIRE(same_object(env, weak_base.c_ptr(), derived.c_ptr()));
        local_java_ref<jDerived> local_from_weak(weak_base);     // weak -> local, down
        REQUIRE(same_object(env, local_from_weak.c_ptr(), derived.c_ptr()));
        weak_java_ref<jDerived> weak_from_weak(weak_base);       // weak -> weak, down
        REQUIRE(same_object(env, weak_from_weak.c_ptr(), derived.c_ptr()));

        auto_java_ref<jBase> auto_base = derived;                // local -> auto, up
        REQUIRE(same_object(env, auto_base.c_ptr(), derived.c_ptr()));
        local_java_ref<jDerived> local_from_auto(auto_base);     // auto -> local, down
        REQUIRE(same_object(env, local_from_auto.c_ptr(), derived.c_ptr()));

        REQUIRE(global_base);
        REQUIRE(weak_base);
        REQUIRE(auto_base);
    }

    SUBCASE("move, local")  { exercise_move_conversions<local_java_ref>(env, derived); }
    SUBCASE("move, global") { exercise_move_conversions<global_java_ref>(env, derived); }
    SUBCASE("move, weak")   { exercise_move_conversions<weak_java_ref>(env, derived); }
    SUBCASE("move, auto")   { exercise_move_conversions<auto_java_ref>(env, derived); }

    SUBCASE("assignment")
    {
        local_java_ref<jBase> base;
        base = derived;                                          // converting copy-assign, up
        REQUIRE(same_object(env, base.c_ptr(), derived.c_ptr()));

        local_java_ref<jDerived> source = derived;
        jobject handle = source.c_ptr();
        local_java_ref<jBase> moved_to;
        moved_to = std::move(source);                            // converting move-assign, up
        REQUIRE(!source);
        REQUIRE(jobject(moved_to.c_ptr()) == handle);

        global_java_ref<jBase> global_base;
        global_base = derived;                                   // converting copy-assign across kinds
        REQUIRE(same_object(env, global_base.c_ptr(), derived.c_ptr()));

        auto_java_ref<jBase> auto_base;
        auto_base = derived.c_ptr();                             // raw -> auto assign, up
        REQUIRE(same_object(env, auto_base.c_ptr(), derived.c_ptr()));
    }

    SUBCASE("null")
    {
        local_java_ref<jBase> null_base;
        local_java_ref<jDerived> local_null(null_base);
        REQUIRE(!local_null);
        global_java_ref<jDerived> global_null(null_base);
        REQUIRE(!global_null);
        weak_java_ref<jDerived> weak_null(null_base);
        REQUIRE(!weak_null);
        local_java_ref<jDerived> moved_null(std::move(null_base));
        REQUIRE(!moved_null);
        REQUIRE(!jstatic_cast<jDerived>(jobject(nullptr)));
    }

    SUBCASE("dynamic")
    {
        const auto & base_class = java_classes::get<Base>();
        const auto & derived_class = java_classes::get<Derived>();
        const auto & enum_class = java_classes::get<AnEnum>();

        local_java_ref<jobject> obj = derived;
        local_java_ref<jBase> base = derived;

        auto from_obj = jdynamic_cast(env, derived_class, obj);           // down from Object
        REQUIRE(same_object(env, from_obj.c_ptr(), derived.c_ptr()));
        auto from_base = jdynamic_cast(env, derived_class, base);         // declared down
        REQUIRE(same_object(env, from_base.c_ptr(), derived.c_ptr()));
        auto up = jdynamic_cast(env, base_class, derived);                // declared up
        REQUIRE(same_object(env, up.c_ptr(), derived.c_ptr()));
        auto identity = jdynamic_cast(env, derived_class, derived);       // same type
        REQUIRE(same_object(env, identity.c_ptr(), derived.c_ptr()));
        REQUIRE(obj);                                                     // sources intact
        REQUIRE(base);

        global_java_ref<jBase> global_base = derived;                     // other source kinds
        REQUIRE(same_object(env, jdynamic_cast(env, derived_class, global_base).c_ptr(), derived.c_ptr()));
        weak_java_ref<jBase> weak_base = derived;
        REQUIRE(same_object(env, jdynamic_cast(env, derived_class, weak_base).c_ptr(), derived.c_ptr()));
        auto_java_ref<jBase> auto_base = derived;
        REQUIRE(same_object(env, jdynamic_cast(env, derived_class, auto_base).c_ptr(), derived.c_ptr()));

        REQUIRE(!jdynamic_cast(env, enum_class, obj));                    // wrong runtime type
        REQUIRE(!jdynamic_cast(env, enum_class, base));                   // cross-cast, wrong runtime type

        local_java_ref<jAnEnum> mislabeled(obj);                          // deliberately wrong unchecked downcast
        auto cross = jdynamic_cast(env, derived_class, mislabeled);       // cross-cast, right runtime type
        REQUIRE(same_object(env, cross.c_ptr(), derived.c_ptr()));

        REQUIRE(!jdynamic_cast(env, derived_class, local_java_ref<jBase>())); // null
    }
}

TEST_SUITE_END();
