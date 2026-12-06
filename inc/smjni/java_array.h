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

#ifndef HEADER_JAVA_ARRAY_H_INCLUDED
#define HEADER_JAVA_ARRAY_H_INCLUDED

#include <smjni/jni_provider.h>
#include <smjni/java_ref.h>

#include <stdexcept>
#include <algorithm>

#if __cpp_lib_ranges >= 201911L
    #include <ranges>
#endif

namespace smjni
{
    template<typename T>
    class java_array_access_base
    {
    public:
        java_array_access_base(const java_array_access_base &) = delete;
        java_array_access_base & operator=(const java_array_access_base &) = delete;

        constexpr jsize size() const noexcept
        {
            return m_length;
        }
        constexpr bool empty() const noexcept
        {
            return m_length == 0;
        }
    protected:
        java_array_access_base(JNIEnv * env, const auto_java_ref<T> & array):
            m_env(env),
            m_array(array.c_ptr()),
            m_length(m_array ? m_env->GetArrayLength(m_array) : 0)
        {
            java_exception::check(env);
        }

        java_array_access_base(java_array_access_base && src) noexcept:
            m_env(src.m_env),
            m_array(std::exchange(src.m_array, nullptr)),
            m_length(std::exchange(src.m_length, 0))

        {}
        
    protected:
        JNIEnv * const m_env = nullptr;
        T m_array = nullptr;
        jsize m_length = 0;
    };


    template<typename T, bool IsObject = std::is_convertible<typename java_type_traits<T>::element_type, jobject>::value>
    class java_array_access;
    
    template<typename T, bool IsObject = std::is_convertible<typename java_type_traits<T>::element_type, jobject>::value>
    java_array_access(JNIEnv * env, T array) -> java_array_access<T, IsObject>;

    template<typename T, typename Traits, bool IsObject = std::is_convertible<typename java_type_traits<T>::element_type, jobject>::value> 
    java_array_access(JNIEnv * env, const java_ref<T, Traits> & array) -> java_array_access<T, IsObject>;

    template<typename T>
    class java_array_access<T, /*is_object*/ true> : public java_array_access_base<T>
    {
    public:
        typedef typename java_type_traits<T>::element_type element_type;
        
        class const_iterator;
        class iterator;
    private:
        
        class proxy
        {
            friend class const_iterator;
            friend class iterator;
            friend class java_array_access;
        public:
            operator local_java_ref<element_type>() const
                { return jattach(m_parent->m_env, m_parent->get(m_idx)); }
            void operator=(element_type el) const
                { m_parent->set(m_idx, el); }
            void operator=(const local_java_ref<element_type> & el) const
                { m_parent->set(m_idx, el.c_ptr()); }
            
            //proxy is a "reference", assign the referrent 
            void operator=(const proxy & src) const
                { *this = local_java_ref<element_type>(src); }

            //proxy is a "reference", swap the referrent
            friend void swap(proxy lhs, proxy rhs) noexcept
            {
                local_java_ref<element_type> temp = lhs;
                lhs = local_java_ref<element_type>(rhs);
                rhs = temp;
            }
        private:
            proxy() noexcept:
                m_parent(nullptr),
                m_idx(0)
            {}
            proxy(java_array_access & parent, jsize idx) noexcept:
                m_parent(&parent),
                m_idx(idx)
            {}
            
        private:
            java_array_access * const m_parent;
            jsize m_idx;
        };
    public:
        class iterator 
        {
            friend class const_iterator;
            friend class java_array_access;
        public:
            typedef std::random_access_iterator_tag  iterator_category;
            typedef local_java_ref<element_type>  value_type;
            typedef std::make_signed_t<jsize>  difference_type;
            typedef void pointer;
            typedef proxy reference;
        public:
            iterator() noexcept = default;

            void swap(iterator & other) noexcept
            {
                std::swap(m_parent, other.m_parent);
                std::swap(m_idx, other.m_idx);
            }
            friend void swap(iterator & lhs, iterator & rhs) noexcept
                { lhs.swap(rhs); }
            
            proxy operator*() const
                { return proxy(*m_parent, m_idx); }
            proxy operator[](jsize dist) const
                { return proxy(*m_parent, m_idx + dist); }
            iterator & operator++() noexcept
            {
                ++m_idx;
                return *this;
            }
            iterator & operator--() noexcept
            {
                --m_idx;
                return *this;
            }
            iterator & operator+=(jsize dist) noexcept
            {
                m_idx += dist;
                return *this;
            }
            iterator & operator-=(jsize dist) noexcept
            {
                m_idx -= dist;
                return *this;
            }
            iterator operator++(int) noexcept
            {
                iterator ret(*this);
                ++m_idx;
                return ret;
            }
            iterator operator--(int) noexcept
            {
                iterator ret(*this);
                --m_idx;
                return ret;
            }
            friend iterator operator+(const iterator & me, jsize dist) noexcept
                { return iterator(*me.m_parent, me.m_idx + dist); }
            friend iterator operator+(jsize dist, const iterator & me) noexcept
                { return iterator(*me.m_parent, me.m_idx + dist); }
            friend iterator operator-(const iterator & me, jsize dist) noexcept
                { return iterator(*me.m_parent, me.m_idx - dist); }
            friend jsize operator-(const iterator & lhs, const iterator & rhs) noexcept
                { return lhs.m_idx - rhs.m_idx; }

            bool operator==(const iterator & rhs) const noexcept
                { return m_idx == rhs.m_idx; }
            bool operator!=(const iterator & rhs) const noexcept
                { return !(*this == rhs); }
            bool operator<(const iterator & rhs) const noexcept
                { return m_idx < rhs.m_idx; }
            bool operator<=(const iterator & rhs) const noexcept
                { return m_idx <= rhs.m_idx; }
            bool operator>(const iterator & rhs) const noexcept
                { return !(*this <= rhs); }
            bool operator>=(const iterator & rhs) const noexcept
                { return !(*this < rhs); }
        private:
            iterator(java_array_access & parent, jsize idx) noexcept:
                m_parent(&parent), 
                m_idx(idx)
            {}
        private:
            java_array_access * m_parent = nullptr;
            jsize m_idx = 0;
        };
        
        class const_iterator 
        {
            friend class java_array_access;
        public:
            typedef std::random_access_iterator_tag  iterator_category;
            typedef local_java_ref<element_type>  value_type;
            typedef std::make_signed_t<jsize>  difference_type;
            typedef void pointer;
            typedef local_java_ref<element_type> reference;
        public:
            const_iterator() noexcept = default;
            
            const_iterator(const iterator & it) noexcept:
                m_parent(it.m_parent),
                m_idx(it.m_idx)
            {}
            void swap(const_iterator & other) noexcept
            {
                std::swap(m_parent, other.m_parent);
                std::swap(m_idx, other.m_idx);
            }
            friend constexpr void swap(const_iterator & lhs, const_iterator & rhs) noexcept
                { lhs.swap(rhs); }

            local_java_ref<element_type> operator*() const
                { return jattach(m_parent->m_env, m_parent->get(m_idx)); }
            local_java_ref<element_type> operator[](jsize dist) const
                { return jattach(m_parent->m_env, m_parent->get(m_idx + dist)); }
            const_iterator & operator++() noexcept
            {
                ++m_idx;
                return *this;
            }
            const_iterator & operator--() noexcept
            {
                --m_idx;
                return *this;
            }
            const_iterator & operator+=(jsize dist) noexcept
            {
                m_idx += dist;
                return *this;
            }
            const_iterator & operator-=(jsize dist) noexcept
            {
                m_idx -= dist;
                return *this;
            }
            const_iterator operator++(int) noexcept
            {
                const_iterator ret(*this);
                ++m_idx;
                return ret;
            }
            const_iterator operator--(int) noexcept
            {
                const_iterator ret(*this);
                --m_idx;
                return ret;
            }
            friend const_iterator operator+(const const_iterator & me, jsize dist) noexcept
                { return const_iterator(*me.m_parent, me.m_idx + dist); }
            friend const_iterator operator+(jsize dist, const const_iterator & me) noexcept
                { return const_iterator(*me.m_parent, me.m_idx + dist); }
            friend const_iterator operator-(const const_iterator & me, jsize dist) noexcept
                { return const_iterator(*me.m_parent, me.m_idx - dist); }
            friend jsize operator-(const const_iterator & lhs, const const_iterator & rhs) noexcept
                { return lhs.m_idx - rhs.m_idx; }

            bool operator==(const const_iterator & rhs) const noexcept
                { return m_idx == rhs.m_idx; }
            bool operator!=(const const_iterator & rhs) const noexcept
                { return !(*this == rhs); }
            bool operator<(const const_iterator & rhs) const noexcept
                { return m_idx < rhs.m_idx; }
            bool operator<=(const const_iterator & rhs) const noexcept
                { return m_idx <= rhs.m_idx; }
            bool operator>(const const_iterator & rhs) const noexcept
                { return !(*this <= rhs); }
            bool operator>=(const const_iterator & rhs) const noexcept
                { return !(*this < rhs); }
        private:
            const_iterator(const java_array_access & parent, jsize idx) noexcept:
                m_parent(&parent), 
                m_idx(idx)
            {}
        private:
            const java_array_access * m_parent = nullptr;
            jsize m_idx = 0;
        };
        
        typedef std::reverse_iterator<iterator> reverse_iterator;
        typedef std::reverse_iterator<const_iterator> const_reverse_iterator;
        
        typedef jsize size_type;
        typedef jlong difference_type;
        
        typedef local_java_ref<element_type> value_type;
        typedef proxy reference;
        typedef local_java_ref<element_type> const_reference;
        typedef void pointer;
        typedef void const_pointer;
    public:
        java_array_access(JNIEnv * env, const auto_java_ref<T> & array):
            java_array_access_base<T>(env, array)
        {}
        //don't pass temporaries to java_array_access!!!
        template<typename Traits>
        java_array_access(JNIEnv * env, java_ref<T, Traits> && array) = delete;

        java_array_access(java_array_access && src) noexcept:
            java_array_access_base<T>(std::move(src))
        {}

        java_array_access & operator=(java_array_access && src) noexcept
        {
            if (this != &src) 
            {
                this->~java_array_access();
                new (this) java_array_access(std::move(src));
            }
            return *this;
        }
        
        const_iterator begin() const noexcept
            { return const_iterator(*this, 0); }
        iterator begin() noexcept
            { return iterator(*this, 0); }
        const_iterator cbegin() const noexcept
            { return const_iterator(*this, 0); }
        const_iterator end() const noexcept
            { return const_iterator(*this, this->m_length); }
        iterator end() noexcept
            { return iterator(*this, this->m_length); }
        const_iterator cend() const noexcept
            { return const_iterator(*this, this->m_length); }
        const_reverse_iterator rbegin() const noexcept
            { return const_reverse_iterator(end()); }
        reverse_iterator rbegin() noexcept
            { return reverse_iterator(end()); }
        const_reverse_iterator crbegin() const noexcept
            { return const_reverse_iterator(cend()); }
        const_reverse_iterator rend() const noexcept
            { return const_reverse_iterator(begin()); }
        reverse_iterator rend() noexcept
            { return reverse_iterator(begin()); }
        const_reverse_iterator crend() const noexcept
            { return const_reverse_iterator(cbegin()); }
        
        local_java_ref<element_type> operator[](jsize idx) const
            { return jattach(this->m_env, get(idx)); }
        proxy operator[](jsize idx) noexcept
            { return proxy(*this, idx); }
        local_java_ref<element_type> at(jsize idx) const
        {
            if (idx < 0 || idx >= this->m_length)
                throw std::out_of_range("index out of range");
            return (*this)[idx];
        }
        proxy at(jsize idx)
        {
            if (idx < 0 || idx >= this->m_length)
                throw std::out_of_range("index out of range");
            return (*this)[idx];
        }
        local_java_ref<element_type> front() const
            { return (*this)[0]; }
        proxy front() noexcept
            { return (*this)[0]; }
        local_java_ref<element_type> back() const
            { return (*this)[this->m_length - 1]; }
        proxy back() noexcept
            { return (*this)[this->m_length - 1]; }
        
    
    private:
        element_type get(jsize index) const
        {
            element_type ret = static_cast<element_type>(this->m_env->GetObjectArrayElement(this->m_array, index));
            java_exception::check(this->m_env);
            return ret;
        }
        
        void set(jsize index, element_type value)
        {
            this->m_env->SetObjectArrayElement(this->m_array, index, value);
            java_exception::check(this->m_env);
        }
    };
        
    template<typename T>
    class java_array_access<T, /*is_object*/ false> : public java_array_access_base<T>
    {
    public:
        typedef typename java_type_traits<T>::element_type element_type;
        
        typedef element_type * iterator;
        typedef const element_type * const_iterator;
        typedef std::reverse_iterator<iterator> reverse_iterator;
        typedef std::reverse_iterator<const_iterator> const_reverse_iterator;
        
        typedef jsize size_type;
        typedef std::make_signed_t<jlong> difference_type;
        
        typedef element_type value_type;
        typedef element_type & reference;
        typedef element_type & const_reference;
        typedef element_type * pointer;
        typedef const element_type * const_pointer;
    public:
        java_array_access(JNIEnv * env, const auto_java_ref<T> & array):
            java_array_access_base<T>(env, array),
            m_data(array ? java_type_traits<T>::get_array_elements(env, array.c_ptr(), nullptr) : nullptr)
        {
            if (array && !this->m_data)
            {
                java_exception::check(env);
                SMJNI_THROW_JAVA_PROBLEM("cannot access java array");
            }
        }
        //don't pass temporaries to java_array_access!!!
        template<typename Traits>
        java_array_access(JNIEnv * env, java_ref<T, Traits> && array) = delete;
        
        java_array_access(java_array_access && src) noexcept:
            java_array_access_base<T>(std::move(src)),
            m_data(std::exchange(src.m_data, nullptr))
        {}

        java_array_access & operator=(java_array_access && src) noexcept
        {
            if (this != &src) 
            {
                this->~java_array_access();
                new (this) java_array_access(std::move(src));
            }
            return *this;
        }

        ~java_array_access()
        {
            if (this->m_data)
                java_type_traits<T>::release_array_elements(this->m_env, this->m_array, this->m_data, JNI_ABORT);
        }
        
        void commit(bool done = true)
        {
            if (done)
            {
                java_type_traits<T>::release_array_elements(this->m_env, this->m_array, this->m_data, 0);
                m_data = nullptr;
            }
            else
            {
                java_type_traits<T>::release_array_elements(this->m_env, this->m_array, this->m_data, JNI_COMMIT);
            }
        }
        
        const element_type * begin() const noexcept
            { return this->m_data; }
        element_type * begin() noexcept
            { return this->m_data; }
        const element_type * cbegin() const noexcept
            { return this->m_data; }
        const element_type * end() const noexcept
            { return this->m_data + this->m_length; }
        element_type * end() noexcept
            { return this->m_data + this->m_length; }
        const element_type * cend() const noexcept
            { return this->m_data + this->m_length; }
        const_reverse_iterator rbegin() const noexcept
            { return const_reverse_iterator(this->m_data + this->m_length); }
        reverse_iterator rbegin() noexcept
            { return reverse_iterator(this->m_data + this->m_length); }
        const_reverse_iterator crbegin() const noexcept
            { return const_reverse_iterator(this->m_data + this->m_length); }
        const_reverse_iterator rend() const noexcept
            { return const_reverse_iterator(this->m_data); }
        reverse_iterator rend() noexcept
            { return reverse_iterator(this->m_data); }
        const_reverse_iterator crend() const noexcept
            { return const_reverse_iterator(this->m_data);}
        
        const element_type & operator[](jsize idx) const noexcept
            { return this->m_data[idx]; }
        element_type & operator[](jsize idx) noexcept
            { return this->m_data[idx]; }
        const element_type & at(jsize idx) const
        {
            if (idx < 0 || idx >= this->m_length)
                throw std::out_of_range("index out of range");
            return this->m_data[idx];
        }
        element_type & at(jsize idx)
        {
            if (idx < 0 || idx >= this->m_length)
                throw std::out_of_range("index out of range");
            return this->m_data[idx];
        }
        const element_type & front() const noexcept
            { return this->m_data[0]; }
        element_type & front() noexcept
            { return this->m_data[0]; }
        const element_type & back() const noexcept
            { return this->m_data[this->m_length - 1]; }
        element_type & back() noexcept
            { return this->m_data[this->m_length - 1]; }
        const element_type * data() const noexcept
            { return this->m_data; }
        element_type * data() noexcept
            { return this->m_data; }
    private:
        element_type * m_data = nullptr;
    };
    
    template<typename T>  
    std::enable_if_t<std::is_convertible<T, jobject>::value,
    local_java_ref<java_array_type_of_t<T>>> java_array_create(JNIEnv * env, const java_class<T> & cls, jsize size,
                                                               typename java_type_traits<T>::arg_type initial_value = nullptr)
    {
        auto ret = static_cast<java_array_type_of_t<T>>(env->NewObjectArray(size, cls.c_ptr(), argument_to_java(initial_value)));
        if (!ret)
        {
            java_exception::check(env);
            SMJNI_THROW_JAVA_PROBLEM("cannot create java array");
        }
        return jattach(env, ret);
    }   

    template<typename T>  
    std::enable_if_t<!std::is_convertible<T, jobject>::value,  
    local_java_ref<java_array_type_of_t<T>>> java_array_create(JNIEnv * env, jsize size)
    {
        auto array = java_type_traits<T>::new_array(env, size);
        if (!array)
        {
            java_exception::check(env);
            SMJNI_THROW_JAVA_PROBLEM("cannot create java array");
        }
        return jattach(env, array);
    }

    

    #if __cpp_lib_ranges < 201911L

        template<typename T, typename It>  
        std::enable_if_t<!std::is_convertible<T, jobject>::value &&
                         std::is_convertible_v<typename std::iterator_traits<It>::iterator_category, std::forward_iterator_tag>,  
        local_java_ref<java_array_type_of_t<T>>> java_array_create(JNIEnv * env, It first, It last)
        {
            auto res = java_array_create<T>(env, size_to_java(std::distance(first, last)));
            java_array_access<java_array_type_of_t<T>> res_access(env, res.c_ptr());
            std::copy(first, last, res_access.begin());
            res_access.commit(true);
            return res;
        }

    #else
        template<typename T, std::forward_iterator It1, std::sentinel_for<It1> It2>  
        requires(!std::is_convertible_v<T, jobject> &&
                 std::is_convertible_v<std::iter_reference_t<It1>, T>)
        local_java_ref<java_array_type_of_t<T>> java_array_create(JNIEnv * env, It1 first, It2 last)
        {
            auto res = java_array_create<T>(env, size_to_java(std::ranges::distance(first, last)));
            java_array_access<java_array_type_of_t<T>> res_access(env, res.c_ptr());
            std::ranges::copy(first, last, res_access.begin());
            res_access.commit(true);
            return res;
        }


        template<typename T, std::ranges::forward_range R>
        requires(!std::is_convertible_v<T, jobject> &&
                 std::is_convertible_v<std::ranges::range_reference_t<R>, T>)
        inline local_java_ref<java_array_type_of_t<T>> java_array_create(JNIEnv * env, R && range)
            { return java_array_create<T>(env, std::ranges::begin(range), std::ranges::end(range)); }

    #endif

    template<typename T>
    std::enable_if_t<!std::is_convertible<T, jobject>::value,
    void> java_array_set_region(JNIEnv * env, const auto_java_ref<java_array_type_of_t<T>> & array, jsize start, jsize len, const T * buf)
    {
        java_type_traits<T>::set_array_region(env, array.c_ptr(), start, len, buf);
        java_exception::check(env);
    }

    template<typename T>
    std::enable_if_t<!std::is_convertible<T, jobject>::value,
    void> java_array_get_region(JNIEnv * env, const auto_java_ref<java_array_type_of_t<T>> & array, jsize start, jsize len, T * buf)
    {
        java_type_traits<T>::get_array_region(env, array.c_ptr(), start, len, buf);
        java_exception::check(env);
    }

    #if __cpp_lib_ranges >= 201911L

        template<std::ranges::contiguous_range R>
        requires(!std::is_convertible_v<std::ranges::range_value_t<R>, jobject>)
        void java_array_set_region(JNIEnv * env, 
                                   const auto_java_ref<java_array_type_of_t<std::ranges::range_value_t<R>>> & array, 
                                   jsize start, const R & range)
            { java_array_set_region(env, array, start, size_to_java(std::size(range)), std::data(range)); }

        template<std::ranges::contiguous_range R>
        requires(!std::is_convertible_v<std::ranges::range_value_t<R>, jobject> &&
                 std::ranges::borrowed_range<R> &&
                 !std::is_const_v<std::remove_reference_t<std::ranges::range_reference_t<R>>>)
        void java_array_get_region(JNIEnv * env, 
                                   const auto_java_ref<java_array_type_of_t<std::ranges::range_value_t<R>>> & array, 
                                   jsize start, R && range)
            { java_array_get_region(env, array, start, size_to_java(std::size(range)), std::data(range)); }

    #endif
}

#endif //HEADER_JAVA_ARRAY_H_INCLUDED
