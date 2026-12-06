/*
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

#include <vector>
#include <array>
#include <iterator>
#include <algorithm>
#include <list>
#if __cpp_lib_ranges >= 201911L
    #include <span>
    #include <ranges>
#endif

using namespace smjni;

TEST_SUITE_BEGIN("array");

template class smjni::java_array_access<jintArray>;
template class smjni::java_array_access<jobjectArray>;

//java_array_access accepts raw and named refs but not temporary owning refs
template<class Array>
constexpr bool access_accepts_only_named_refs()
{
    static_assert(std::is_constructible_v<java_array_access<Array>, JNIEnv *, Array>);
    static_assert(std::is_constructible_v<java_array_access<Array>, JNIEnv *, local_java_ref<Array> &>);
    static_assert(std::is_constructible_v<java_array_access<Array>, JNIEnv *, const global_java_ref<Array> &>);
    static_assert(!std::is_constructible_v<java_array_access<Array>, JNIEnv *, local_java_ref<Array>>);
    static_assert(!std::is_constructible_v<java_array_access<Array>, JNIEnv *, global_java_ref<Array>>);
    return true;
}
static_assert(access_accepts_only_named_refs<jintArray>());
static_assert(access_accepts_only_named_refs<jobjectArray>());

#if __cpp_lib_ranges >= 201911L
    static_assert(std::ranges::contiguous_range<java_array_access<jintArray>>);
    static_assert(std::ranges::random_access_range<java_array_access<jobjectArray>>);
    static_assert(!std::ranges::contiguous_range<java_array_access<jobjectArray>>);

    //proxies are references: assignment through a const proxy writes the element
    static_assert(std::indirectly_writable<java_array_access<jobjectArray>::iterator, jobject>);
    static_assert(std::indirectly_writable<java_array_access<jobjectArray>::iterator, local_java_ref<jobject>>);
    static_assert(std::indirectly_writable<java_array_access<jobjectArray>::iterator,
                                           std::iter_reference_t<java_array_access<jobjectArray>::iterator>>);

    //java_array_get_region range destination: mutable and borrowed
    template<class R>
    constexpr bool can_get_region = requires(JNIEnv * env, local_java_ref<jintArray> & array, R && range) {
        java_array_get_region(env, array, 0, std::forward<R>(range));
    };
    static_assert(can_get_region<std::vector<jint> &>);
    static_assert(can_get_region<std::array<jint, 2> &>);
    static_assert(can_get_region<std::span<jint>>);
    static_assert(can_get_region<std::span<jint, 2>>);
    static_assert(!can_get_region<std::vector<jint>>);
    static_assert(!can_get_region<std::span<const jint>>);
    static_assert(!can_get_region<const std::vector<jint> &>);
#endif

TEST_CASE( "testPrimitive" )
{
    JNIEnv * env = jni_provider::get_jni();

    {
        auto arr = java_array_create<jint>(env, 5);
        java_array_access<jintArray> acc(env, arr);
        CHECK(acc.size() == 5);
        CHECK(acc.at(0) == 0);
        acc[0] = 7;
        acc[4] = 5;
        CHECK(acc.at(0) == 7);
        CHECK(acc.front() == 7);
        CHECK(acc.back() == 5);

        java_array_access<jintArray> acc1 = std::move(acc);
        CHECK(acc.size() == 0);
        CHECK(acc1[0] == 7);

        std::vector<jint> vec;
        std::copy(acc1.begin(), acc1.end(), std::back_inserter(vec));
        CHECK(vec == std::vector<jint>{7, 0, 0, 0, 5});
    }

    {
        std::vector<jint> vec = {1, 2, 3};
        auto arr = java_array_create<jint>(env, vec.begin(), vec.end());
        java_array_access<jintArray> acc(env, arr);
        CHECK(std::equal(vec.begin(), vec.end(), acc.begin(), acc.end()));
    }

    //non-random-access iterators
    {
        std::list<jint> list = {1, 2, 3};
        auto arr = java_array_create<jint>(env, list.begin(), list.end());
        java_array_access<jintArray> acc(env, arr);
        CHECK(std::equal(list.begin(), list.end(), acc.begin(), acc.end()));
    }
    #if __cpp_lib_ranges >= 201911L

        {
            std::vector<jint> vec = {1, 2, 3};
            auto arr = java_array_create<jint>(env, vec);
            java_array_access<jintArray> acc(env, arr);
            CHECK(std::ranges::equal(vec, acc));
        }

        //non-random-access range
        {
            std::list<jint> list = {1, 2, 3};
            auto arr = java_array_create<jint>(env, list);
            java_array_access<jintArray> acc(env, arr);
            CHECK(std::ranges::equal(list, acc));
        }

        //C++20 forward range whose iterators are only input iterators in C++17 terms
        {
            auto arr = java_array_create<jint>(env, std::views::iota(1, 4));
            java_array_access<jintArray> acc(env, arr);
            CHECK(std::ranges::equal(std::vector<jint>{1, 2, 3}, acc));
        }

        //view over a non-random-access range
        {
            std::list<jint> list = {1, 2, 3};
            auto arr = java_array_create<jint>(env, list | std::views::transform([](jint i) { return i * 2; }));
            java_array_access<jintArray> acc(env, arr);
            CHECK(std::ranges::equal(std::vector<jint>{2, 4, 6}, acc));
        }

        //iterator and sentinel of different types
        {
            auto view = std::views::iota(1) | std::views::take_while([](jint i) { return i < 4; });
            static_assert(!std::is_same_v<decltype(view.begin()), decltype(view.end())>);
            auto arr = java_array_create<jint>(env, view.begin(), view.end());
            java_array_access<jintArray> acc(env, arr);
            CHECK(std::ranges::equal(std::vector<jint>{1, 2, 3}, acc));
        }

    #endif

    {
        std::vector<jint> vec = {1, 2, 3};
        auto arr = java_array_create<jint>(env, vec.begin(), vec.end());
        jint buf[2];
        java_array_get_region(env, arr, 1, 2, buf);
        CHECK(buf[0] == 2);
        CHECK(buf[1] == 3);
        buf[0] = 5;
        buf[1] = 6;
        java_array_set_region(env, arr, 1, 2, buf);
        java_array_access<jintArray> acc(env, arr);
        CHECK(acc[1] == 5);
        CHECK(acc[2] == 6);
        
    }

    #if __cpp_lib_ranges >= 201911L

        {
            std::vector<jint> vec = {1, 2, 3};
            auto arr = java_array_create<jint>(env, vec.begin(), vec.end());
            std::array<jint, 2> buf;
            java_array_get_region(env, arr, 1, buf);
            CHECK(buf[0] == 2);
            CHECK(buf[1] == 3);
            buf[0] = 5;
            buf[1] = 6;
            java_array_set_region(env, arr, 1, buf);
            java_array_access<jintArray> acc(env, arr);
            CHECK(acc[1] == 5);
            CHECK(acc[2] == 6);
            
        }
    #endif
}

TEST_CASE( "testObject" ) 
{
    JNIEnv * env = jni_provider::get_jni();

    {
        auto arr = java_array_create(env, java_runtime::object(), 5);
        java_array_access<jobjectArray> acc(env, arr);
        CHECK(acc.size() == 5);
        {
            local_java_ref<jobject> obj = acc.at(0);
            CHECK(!obj);
            acc[0] = java_string_create(env, "abc");
            obj = acc.at(0);
            CHECK(obj);
        }

        std::vector<std::string> buf;
        for(local_java_ref<jobject> obj: acc) {
            if (obj) {
                buf.push_back(java_string_to_cpp(env, auto_java_ref<jstring>(obj)));
            }
        }
        CHECK(buf == std::vector<std::string>{ "abc" });
    }

    {
        auto str = java_string_create(env, "abc");
        auto arr = java_array_create(env, java_runtime::object(), 5, str);
        const java_array_access<jobjectArray> acc(env, arr);
        std::vector<std::string> buf;
        for(local_java_ref<jobject> obj: acc) {
            if (obj) {
                buf.push_back(java_string_to_cpp(env, auto_java_ref<jstring>(obj)));
            }
        }
        CHECK(buf == std::vector<std::string>{ "abc", "abc", "abc", "abc", "abc" });
    }

}

TEST_CASE( "testObjectProxyAssignment" )
{
    JNIEnv * env = jni_provider::get_jni();

    auto make = [env](std::initializer_list<const char *> values) {
        auto arr = java_array_create(env, java_runtime::object(), size_to_java(values.size()));
        java_array_access<jobjectArray> acc(env, arr);
        jsize i = 0;
        for(const char * value: values)
            acc[i++] = java_string_create(env, value);
        return arr;
    };
    auto contents = [env](const java_array_access<jobjectArray> & acc) {
        std::vector<std::string> ret;
        for(local_java_ref<jobject> obj: acc)
            ret.push_back(java_string_to_cpp(env, auto_java_ref<jstring>(obj)));
        return ret;
    };

    {
        auto arr = make({"a", "b", "c"});
        java_array_access<jobjectArray> acc(env, arr);
        acc[0] = acc[2];
        CHECK(contents(acc) == std::vector<std::string>{"c", "b", "c"});
    }

    {
        auto arr = make({"a", "b", "c"});
        java_array_access<jobjectArray> acc(env, arr);
        std::reverse(acc.begin(), acc.end());
        CHECK(contents(acc) == std::vector<std::string>{"c", "b", "a"});
    }

    {
        auto src = make({"a", "b", "c"});
        auto dst = make({"x", "y", "z"});
        java_array_access<jobjectArray> src_acc(env, src);
        java_array_access<jobjectArray> dst_acc(env, dst);
        std::copy(src_acc.begin(), src_acc.end(), dst_acc.begin());
        CHECK(contents(dst_acc) == std::vector<std::string>{"a", "b", "c"});
    }

    #if __cpp_lib_ranges >= 201911L

        {
            auto src = make({"a", "b", "c"});
            auto dst = make({"x", "y", "z"});
            const java_array_access<jobjectArray> src_acc(env, src);
            java_array_access<jobjectArray> dst_acc(env, dst);
            std::ranges::copy(src_acc, dst_acc.begin());
            CHECK(contents(dst_acc) == std::vector<std::string>{"a", "b", "c"});
        }

    #endif
}

TEST_SUITE_END();