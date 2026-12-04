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

#include <vector>
#include <iterator>

#include <smjni/java_string.h>
#include <smjni/java_exception.h>
#include <smjni/java_runtime.h>

using namespace smjni;

#define FIXED_MESSAGE(name, text) static constexpr struct { bool allocated; char chars[internal::string_array(text).size() + 1];} name = { false, text }

FIXED_MESSAGE(g_defaultWhat, "smjni::java_exception");
static constexpr char g_defaultWhatPrefix[] = "smjni::java_exception: ";
    
    

const char * java_exception::what() const noexcept
{ 
    if (auto ptr = m_what.load(std::memory_order_acquire); !ptr)
    {
        try
        {
            assign_what_once(do_what()); 
        }
        catch(java_exception & ex)
        {
            //prevent recursive cascade by pre-calculating ex.what()
            try 
            {
                ex.assign_what_once(ex.do_what());
            }
            catch(std::exception &)
            {
                ex.assign_what_once(std::unique_ptr<message>((message *)&g_defaultWhat));
            }
            internal::do_log_error(ex, "exception while trying to produce exception description\n");

            assign_what_once(std::unique_ptr<message>((message *)&g_defaultWhat));
        }
        catch(std::exception & ex)
        {
            internal::do_log_error(ex, "exception while trying to produce exception description\n");
                    
            assign_what_once(std::unique_ptr<message>((message *)&g_defaultWhat));
        }

        return m_what.load(std::memory_order_acquire)->chars;
    }
    else
    {
        return ptr->chars;
    }
}

namespace 
{
    struct counter
    {
        typedef std::output_iterator_tag iterator_category;
        typedef void value_type;
        typedef void difference_type;
        typedef void pointer;
        typedef void reference;
  
        size_t & value;

        counter & operator=(char) 
        {
            ++value;
            return *this;
        }

        counter & operator*() { return *this; }
        counter & operator++() { return *this; }
        counter operator++(int) { return *this; }
    };
}

std::unique_ptr<java_exception::message> java_exception::do_what() const
{
    JNIEnv * jenv = jni_provider::get_jni();
    auto text = java_runtime::object().toString(jenv, m_throwable.c_ptr());
    java_string_access textAccess(jenv, text);
    size_t convertedLength = 0;
    utf16_to_utf8(textAccess.begin(), textAccess.end(), counter{convertedLength});
    auto prefixLength = std::size(g_defaultWhatPrefix) - 1;
    std::unique_ptr<message> ret(message::reserve(prefixLength + convertedLength + 1));
    if (!ret)
        throw std::bad_alloc();
    memcpy(ret->chars, g_defaultWhatPrefix, prefixLength);
    utf16_to_utf8(textAccess.begin(), textAccess.end(), ret->chars + prefixLength);
    ret->chars[prefixLength + convertedLength] = 0;
    return ret;
}

void java_exception::translate(JNIEnv * env, const std::exception & ex) noexcept
{
    if (auto * jex = dynamic_cast<const java_exception *>(&ex)) {
        jex->raise(env);
        return;
    }
    const char * message = ex.what();
    auto java_message = java_string_create(env, message);
    auto exception = java_runtime::throwable().ctor(env, java_message);
    java_exception::raise(env, exception);
}
