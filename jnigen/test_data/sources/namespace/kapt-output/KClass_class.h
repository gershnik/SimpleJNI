#ifndef HEADER_KCLASS_CLASS_H_INCLUDED
#define HEADER_KCLASS_CLASS_H_INCLUDED


//THIS FILE IS AUTO-GENERATED. DO NOT EDIT

#include "type_mapping.h"

namespace foo::bar
{
    class KClass_class : public smjni::java_runtime::simple_java_class<jKClass>
    {
    public:
        KClass_class(JNIEnv * env);

        void register_methods(JNIEnv * env) const;

        jint get_field(JNIEnv * env, const smjni::auto_java_ref<jKClass> & self) const
            { return m_field.get(env, self); }
        smjni::local_java_ref<jKClass> ctor(JNIEnv * env, jint i) const
            { return m_ctor(env, *this, i); }
        void foo(JNIEnv * env, const smjni::auto_java_ref<jKClass> & self) const
            { m_foo(env, self); }
        void bar(JNIEnv * env, const smjni::auto_java_ref<jKClass> & self, const smjni::auto_java_ref<jKClassArray> & arr) const
            { m_bar(env, self, arr); }
    private:
        static jobject JNICALL ext(JNIEnv *, jKClass, jchar c);

        const smjni::java_field<jint, jKClass> m_field;
        const smjni::java_constructor<jKClass, jint> m_ctor;
        const smjni::java_method<void, jKClass> m_foo;
        const smjni::java_method<void, jKClass, jKClassArray> m_bar;

    };


    inline KClass_class::KClass_class(JNIEnv * env):
        simple_java_class(env),
        m_field(env, *this, "field"),
        m_ctor(env, *this),
        m_foo(env, *this, "foo"),
        m_bar(env, *this, "bar")
    {}

    inline void KClass_class::register_methods(JNIEnv * env) const
    {
        register_natives(env, {
            bind_native("ext", ext),
        });
    }

}
#endif
