/*
 Copyright 2014 Smartsheet Inc.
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

#ifndef HEADER_JAVA_TYPE_TRAITS_H_INCLUDED
#define HEADER_JAVA_TYPE_TRAITS_H_INCLUDED


#include <smjni/java_ref.h>
#include <smjni/java_types.h>
#include <smjni/java_cast.h>
#include <smjni/ct_string.h>

#include <limits>
#include <exception>
#include <type_traits>

namespace smjni
{

    SMJNI_FORCE_INLINE jsize size_to_java(size_t size)
    {
        if constexpr (sizeof(size_t) >= sizeof(jsize))
        {
            if (size > size_t(std::numeric_limits<jsize>::max()))
                std::terminate();
            
        }
        return jsize(size);
    }

    SMJNI_FORCE_INLINE jlong size_to_java_long(size_t size)
    {
        if constexpr (sizeof(size_t) >= sizeof(jlong))
        {
            if (size > size_t(std::numeric_limits<jlong>::max()))
                std::terminate();
            
        }
        return jlong(size);
    }

    template<typename T>
    SMJNI_FORCE_INLINE
    std::enable_if_t<std::is_integral_v<T> && std::is_signed_v<T>,
    size_t> java_size_to_cpp(T size)
    {
        if (size < 0)
            std::terminate();
        if constexpr (sizeof(size_t) < sizeof(T))
        {
            if (size > T(std::numeric_limits<size_t>::max()))
                std::terminate();
            
        }
        return size_t(size);
    }

    template<typename T> SMJNI_FORCE_INLINE constexpr T argument_to_java(T val) noexcept
        { return val; }
    template<typename T> SMJNI_FORCE_INLINE T argument_to_java(const auto_java_ref<T> & val) noexcept
        { return val.c_ptr(); }

    template<typename T> SMJNI_FORCE_INLINE constexpr T return_value_from_java(JNIEnv *, T val) noexcept
        { return val; }
    template<typename T> SMJNI_FORCE_INLINE local_java_ref<T *> return_value_from_java(JNIEnv * env, T * val) noexcept
        { return jattach(env, val); }

    //Allows uniform handling of void return
    struct VoidResult
    {};

    SMJNI_FORCE_INLINE void return_value_from_java(JNIEnv * env, VoidResult val) noexcept
        { }

    
    class java_object_base : public _jobject {};
    
    template<typename Elem>
    class java_array_of : public _jobjectArray {};

    namespace internal
    {
        template<typename T> struct java_type_info;

        template<> struct java_type_info<void>
        {
            static constexpr bool is_valid = true;
            static constexpr bool is_array = false;
        };
        template<typename T> struct java_type_info<T *>
        {
            static constexpr bool is_valid = std::is_base_of_v<java_object_base, T>;
            static constexpr bool is_array = false;
        };
        template<typename Elem> struct java_type_info<java_array_of<Elem> *> 
        {
            static constexpr bool is_valid = java_type_info<Elem>::is_valid;
            static constexpr bool is_array = true;
            typedef Elem element_type;
        };
    }

    template<typename T,
                bool IsValid = internal::java_type_info<T>::is_valid,
                bool IsArray = internal::java_type_info<T>::is_array>
    class java_type_traits;

    template<typename T>
    class java_array_type_of
    {
    public: 
        typedef java_array_of<T> * type;
    };

    template<typename T>
    using java_array_type_of_t = typename java_array_type_of<T>::type;

    template<>
    class java_type_traits<void, true, false>
    {
    public:
        typedef void return_type;

        java_type_traits() = delete;
        java_type_traits(const java_type_traits &) = delete;
        java_type_traits & operator=(const java_type_traits &) = delete;

        static constexpr decltype(auto) signature()
        {
            return internal::string_array("V");
        }

        static VoidResult call_method(JNIEnv * jenv, jobject object, jmethodID method, ...)
        {
            va_list vl;
            va_start(vl, method);
            jenv->CallVoidMethodV(object, method, vl);
            va_end(vl);
            return {};
        }

        static VoidResult call_static_method(JNIEnv * jenv, jclass clazz, jmethodID method, ...)
        {
            va_list vl;
            va_start(vl, method);
            jenv->CallStaticVoidMethodV(clazz, method, vl);
            va_end(vl);
            return {};
        }

        static VoidResult call_non_virtual_method(JNIEnv * jenv, jobject object, jclass clazz, jmethodID method, ...)
        {
            va_list vl;
            va_start(vl, method);
            jenv->CallNonvirtualVoidMethodV(object, clazz, method, vl);
            va_end(vl);
            return {};
        }
    };
}

#define HANDLE_PRIMITIVE_JAVA_TYPE(jtype, name, sig) \
    namespace smjni \
    {\
        namespace internal \
        { \
            template<> struct java_type_info<jtype> \
            { \
                static constexpr bool is_valid = true; \
                static constexpr bool is_array = false; \
            }; \
        } \
        template<> \
        class java_type_traits<jtype, true, false> \
        { \
        public: \
            typedef jtype return_type; \
            typedef jtype arg_type; \
            \
            java_type_traits() = delete; \
            java_type_traits(const java_type_traits &) = delete; \
            java_type_traits & operator=(const java_type_traits &) = delete; \
            \
            static constexpr decltype(auto) signature() \
            { \
                return internal::string_array(sig); \
            } \
            \
            static jtype call_method(JNIEnv * jenv, jobject object, jmethodID method, ...) \
            { \
                va_list vl; \
                va_start(vl, method); \
                jtype ret = jenv->Call##name##MethodV(object, method, vl); \
                va_end(vl); \
                return ret;\
            }\
            \
            static jtype call_static_method(JNIEnv * jenv, jclass clazz, jmethodID method, ...)\
            {\
                va_list vl;\
                va_start(vl, method);\
                jtype ret = jenv->CallStatic##name##MethodV(clazz, method, vl);\
                va_end(vl);\
                return ret;\
            }\
            \
            static jtype call_non_virtual_method(JNIEnv * jenv, jobject object, jclass clazz, jmethodID method, ...)\
            {\
                va_list vl;\
                va_start(vl, method);\
                jtype ret = jenv->CallNonvirtual##name##MethodV(object, clazz, method, vl);\
                va_end(vl);\
                return ret;\
            }\
            static jtype get_field(JNIEnv * jenv, jobject object, jfieldID field)\
            {\
               jtype ret = jenv->Get##name##Field(object, field);\
               return ret;\
            }\
            static void set_field(JNIEnv * jenv, jobject object, jfieldID field, jtype val)\
            {\
               jenv->Set##name##Field(object, field, val);\
            }\
            static jtype get_static_field(JNIEnv * jenv, jclass clazz, jfieldID field)\
            {\
               jtype ret = jenv->GetStatic##name##Field(clazz, field);\
               return ret;\
            }\
            static void set_static_field(JNIEnv * jenv, jclass clazz, jfieldID field, jtype val)\
            {\
               jenv->SetStatic##name##Field(clazz, field, val);\
            }\
            static jtype##Array new_array(JNIEnv * jenv, jsize size)\
            {\
               return jenv->New##name##Array(size);\
            }\
            static void set_array_region(JNIEnv * jenv, jtype##Array array, jsize start, jsize len, const jtype * buf)\
            {\
                jenv->Set##name##ArrayRegion(array, start, len, buf);\
            }\
            static void get_array_region(JNIEnv * jenv, jtype##Array array, jsize start, jsize len, jtype * buf)\
            {\
                jenv->Get##name##ArrayRegion(array, start, len, buf);\
            }\
        };\
    }

HANDLE_PRIMITIVE_JAVA_TYPE(jboolean,    Boolean,    "Z");
HANDLE_PRIMITIVE_JAVA_TYPE(jbyte,       Byte,       "B");
HANDLE_PRIMITIVE_JAVA_TYPE(jchar,       Char,       "C");
HANDLE_PRIMITIVE_JAVA_TYPE(jshort,      Short,      "S");
HANDLE_PRIMITIVE_JAVA_TYPE(jint,        Int,        "I");
HANDLE_PRIMITIVE_JAVA_TYPE(jlong,       Long,       "J");
HANDLE_PRIMITIVE_JAVA_TYPE(jfloat,      Float,      "F");
HANDLE_PRIMITIVE_JAVA_TYPE(jdouble,     Double,     "D");

#undef HANDLE_PRIMITIVE_JAVA_TYPE

namespace smjni
{
    template<typename T>
    class java_object_type_base
    {
    public:
        typedef local_java_ref<T> return_type;
        typedef const auto_java_ref<T> & arg_type; 

        java_object_type_base() = delete;
        java_object_type_base(const java_object_type_base &) = delete;
        java_object_type_base & operator=(const java_object_type_base &) = delete;

        static T call_method(JNIEnv * jenv, jobject object, jmethodID method, ...)
        {
            va_list vl;
            va_start(vl, method);
            T ret = static_cast<T>(jenv->CallObjectMethodV(object, method, vl)); 
            va_end(vl);
            return ret;
        }

        static T call_static_method(JNIEnv * jenv, jclass clazz, jmethodID method, ...)
        {
            va_list vl;
            va_start(vl, method);
            T ret = static_cast<T>(jenv->CallStaticObjectMethodV(clazz, method, vl));
            va_end(vl);
            return ret;
        }

        static T call_non_virtual_method(JNIEnv * jenv, jobject object, jclass clazz, jmethodID method, ...)
        {
            va_list vl;
            va_start(vl, method);
            T ret = static_cast<T>(jenv->CallNonvirtualObjectMethodV(object, clazz, method, vl));
            va_end(vl);
            return ret;
        }

        static T get_field(JNIEnv * jenv, jobject object, jfieldID field)
        {
            T ret = static_cast<T>(jenv->GetObjectField(object, field));
            return ret;
        }

        static void set_field(JNIEnv * jenv, jobject object, jfieldID field, T val)
        {
            jenv->SetObjectField(object, field, val);
        }

        static T get_static_field(JNIEnv * jenv, jclass clazz, jfieldID field)
        {
            T ret = static_cast<T>(jenv->GetStaticObjectField(clazz, field));
            return ret;
        }

        static void set_static_field(JNIEnv * jenv, jclass clazz, jfieldID field, T val)
        {
            jenv->SetStaticObjectField(clazz, field, val);
        }

        static T new_object(JNIEnv * jenv, jclass clazz, jmethodID method, ...)
        {
            va_list vl;
            va_start(vl, method);
            T ret = static_cast<T>(jenv->NewObjectV(clazz, method, vl));
            va_end(vl);
            return ret;
        }
    };
}

#define HANDLE_OBJECT_JAVA_TYPE(jtype, name) \
    namespace smjni\
    {\
        namespace internal \
        { \
            template<> struct java_type_info<jtype> \
            { \
                static constexpr bool is_valid = true; \
                static constexpr bool is_array = false; \
            }; \
        } \
        template<> \
        class java_type_traits<jtype, true, false> : public java_object_type_base<jtype> \
        {\
        public:\
            static constexpr decltype(auto) signature() \
            {\
                using internal::string_array;\
                return string_array("L") + \
                        transform(string_array(name), [](char c) {return (c != '.' ? c : '/');}) + \
                        string_array(";");\
            }\
            \
            static constexpr decltype(auto) find_name() \
            {\
                using internal::string_array;\
                return transform(string_array(name), [](char c) {return (c != '.' ? c : '/');}); \
            }\
        };\
    }

HANDLE_OBJECT_JAVA_TYPE(jobject,     "java.lang.Object");
HANDLE_OBJECT_JAVA_TYPE(jstring,     "java.lang.String");
HANDLE_OBJECT_JAVA_TYPE(jthrowable,  "java.lang.Throwable");
HANDLE_OBJECT_JAVA_TYPE(jclass,      "java.lang.Class");

#undef HANDLE_OBJECT_JAVA_TYPE

#define HANDLE_PRIMITIVE_ARRAY_JAVA_TYPE(jtype, name, sig) \
    namespace smjni \
    {\
        namespace internal\
        {\
            template<> struct java_type_info<jtype##Array> \
            { \
                static constexpr bool is_valid = true; \
                static constexpr bool is_array = true; \
                typedef jtype element_type; \
            }; \
        }\
        template<> \
        class java_type_traits<jtype##Array, true, true> : public java_object_type_base<jtype##Array> \
        {\
        public:\
            typedef jtype element_type;\
            \
            static constexpr decltype(auto) signature() \
            {\
                return internal::string_array(sig); \
            }\
            static constexpr decltype(auto) find_name() \
            {\
                return signature();\
            }\
            static void release_array_elements(JNIEnv * env, jtype##Array ar, jtype * data, jint flags)\
            {\
                env->Release##name##ArrayElements(ar, data, flags);\
            }\
            static jtype * get_array_elements(JNIEnv * env, jtype##Array ar, jboolean * copied)\
            {\
                return env->Get##name##ArrayElements(ar, copied);\
            }\
        };\
        template<>\
        class java_array_type_of<jtype>\
        {\
            public: typedef jtype##Array type;\
        };\
    }

HANDLE_PRIMITIVE_ARRAY_JAVA_TYPE(jboolean,    Boolean,    "[Z");
HANDLE_PRIMITIVE_ARRAY_JAVA_TYPE(jbyte,       Byte,       "[B");
HANDLE_PRIMITIVE_ARRAY_JAVA_TYPE(jchar,       Char,       "[C");
HANDLE_PRIMITIVE_ARRAY_JAVA_TYPE(jshort,      Short,      "[S");
HANDLE_PRIMITIVE_ARRAY_JAVA_TYPE(jint,        Int,        "[I");
HANDLE_PRIMITIVE_ARRAY_JAVA_TYPE(jlong,       Long,       "[J");
HANDLE_PRIMITIVE_ARRAY_JAVA_TYPE(jfloat,      Float,      "[F");
HANDLE_PRIMITIVE_ARRAY_JAVA_TYPE(jdouble,     Double,     "[D");

#undef HANDLE_PRIMITIVE_ARRAY_JAVA_TYPE

#define HANDLE_OBJECT_ARRAY_JAVA_TYPE(jtype) \
    namespace smjni \
    {\
        namespace internal \
        {\
            template<> struct java_type_info<jtype##Array> \
            { \
                static constexpr bool is_valid = true; \
                static constexpr bool is_array = true; \
                typedef jtype element_type; \
            };\
        }\
        template<>\
        class java_array_type_of<jtype>\
        {\
            public: typedef jtype##Array type;\
        };\
    }

HANDLE_OBJECT_ARRAY_JAVA_TYPE(jobject);

#undef HANDLE_OBJECT_ARRAY_JAVA_TYPE

namespace smjni {
    template<typename T>
    class java_type_traits<T *, true, false> : public java_object_type_base<T *>
    {
    public:
        static constexpr decltype(auto) signature()
        {
            using internal::string_array;
            return string_array("L") +
                    transform(string_array(T::smjni_java_name()), 
                                [](char c) {return (c != '.' ? c : '/');}) +
                    string_array(";");
        }
        
        static constexpr decltype(auto) find_name()
        {
            using internal::string_array;
            return transform(string_array(T::smjni_java_name()), 
                                [](char c) {return (c != '.' ? c : '/');});
        }
    };

    template<typename T>
    class java_type_traits<T *, true, true> : public java_object_type_base<T *>
    {
    public:
        typedef typename internal::java_type_info<T *>::element_type element_type;
        
        static constexpr decltype(auto) signature()
        {
            using internal::string_array;
            return string_array("[") + java_type_traits<element_type>::signature();
        }
        static constexpr decltype(auto) find_name()
        {
            return signature();
        }
    };
}


#define DEFINE_JAVA_TYPE(type, name) \
        class _##type : public ::smjni::java_object_base { \
        public: \
            static constexpr decltype(auto) smjni_java_name() { return name; } \
        };\
        typedef _##type * type;

#define DEFINE_ARRAY_JAVA_TYPE(type) \
        typedef ::smjni::java_array_type_of_t<type> type##Array;



#endif //HEADER_JAVA_TYPE_TRAITS_H_INCLUDED
