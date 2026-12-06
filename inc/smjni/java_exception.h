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

#ifndef HEADER_JAVA_EXCEPTION_H_INCLUDED
#define HEADER_JAVA_EXCEPTION_H_INCLUDED

#include <atomic>
#include <memory>
#include <string.h>
#include <stdlib.h>

#include <smjni/java_ref.h>

namespace smjni
{

    class java_exception final : public std::exception
    {
    private:
        struct message 
        {
            bool allocated;
            char chars[1];

            void operator delete(void * ptr)
            {  }
            ~message()
            {
                if (this->allocated)
                    free(this);
            }

            static message * copy(const message * src)
            { 
                if (!src)
                    return nullptr;
                auto len = strlen(src->chars);
                auto ret = (message *)malloc(sizeof(message) + len);
                if (!ret)
                    return ret;
                ret->allocated = true;
                memcpy(ret->chars, src->chars, len);
                ret->chars[len] = 0;
                return ret;
            }
            static message * reserve(size_t length)
            {
                auto ret = (message *)malloc(sizeof(message) + length);
                if (!ret)
                    return ret;
                ret->allocated = true;
                ret->chars[0] = 0;
                return ret;
            }
            
        };
    public:
        java_exception(const auto_java_ref<jthrowable> & ex) noexcept :
            m_throwable(ex)
        {}
        ~java_exception()
        {
            if (auto ptr = m_what.load(std::memory_order_relaxed))
                delete ptr;
        }

        java_exception(java_exception && src) noexcept:
            m_throwable(std::move(src.m_throwable)),
            m_what(src.m_what.load(std::memory_order_relaxed))
        {
            src.m_what.store(nullptr, std::memory_order_relaxed);
        }
        
        java_exception & operator=(java_exception && src) noexcept 
        {
            if (this != &src)
            {
                m_throwable = std::move(src.m_throwable);
                message * old_what = m_what.exchange(src.m_what.load(std::memory_order_relaxed), std::memory_order_relaxed);
                src.m_what.store(old_what, std::memory_order_relaxed);
            }
            return *this;
        }

        java_exception(const java_exception & src) noexcept:
            m_throwable(src.m_throwable),
            m_what(message::copy(src.m_what.load(std::memory_order_acquire)))
        {}

        java_exception & operator=(const java_exception & src) noexcept
        {
            java_exception temp(src);
            m_throwable.swap(temp.m_throwable);
            message * old_what = m_what.exchange(temp.m_what.load(std::memory_order_relaxed), std::memory_order_relaxed);
            temp.m_what.store(old_what, std::memory_order_relaxed);
            return *this;
        }
        
        const char * what() const noexcept override;
        
        jthrowable throwable() const noexcept
            { return m_throwable.c_ptr(); }
        
        void raise(JNIEnv * jenv) const
        {
            raise(jenv, m_throwable.c_ptr());
        }
        
        static void check(JNIEnv * jenv)
        {
            auto ex = jattach(jenv, jenv->ExceptionOccurred());
            if (ex)
            {
                jenv->ExceptionClear();
                throw java_exception(ex);
            }
        }
        
        static void raise(JNIEnv * jenv, const auto_java_ref<jthrowable> & jex)
        {
            jint res = jenv->Throw(jex.c_ptr());
            if (res != 0)
                SMJNI_THROW_JAVA_PROBLEM("Cannot throw java exception");
        }
        
        static void translate(JNIEnv * env, const std::exception & ex) noexcept;
        
    protected:
        std::unique_ptr<message> do_what() const;

    private:
        void assign_what_once(std::unique_ptr<message> val) const noexcept
        {
            auto ptr = val.get();
            message * expected = nullptr;
            if (m_what.compare_exchange_strong(expected, ptr, std::memory_order_release, std::memory_order_relaxed))
                val.release();
        }
        
    private:
        global_java_ref<jthrowable> m_throwable;
        mutable std::atomic<message *> m_what{nullptr};
    };
    
    
}



#endif //HEADER_JAVA_EXCEPTION_H_INCLUDED
