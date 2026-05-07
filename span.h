/*
 * span.h
 *
 *  Created on: Jun 18, 2025
 *      Author: sergey
 *
 *  спан на С++14
 *
 */

#ifndef SPAN_H_
#define SPAN_H_

#if __cplusplus >= 202002L
  #include <span>
#else

#include <cstddef>
#include <limits>
#include <type_traits>
#include <memory>
#include <array>
#include <iterator>
#include <utility>
#include <vector>

#ifdef _DEBUG
  #include <cassert>
  #define SPAN_ASSERT(cond) assert(cond)
#else
  #define SPAN_ASSERT(cond) ((void)0)
#endif

namespace nostd {

constexpr std::size_t dynamic_extent = static_cast<std::size_t>(-1);

template <typename _Type, std::size_t _Extent>
class span;

namespace detail {

template<typename _Tp>
constexpr bool is_span = false;

template<typename _Tp, std::size_t _Num>
constexpr bool is_span<span<_Tp, _Num>> = true;

template<typename _Tp>
constexpr bool is_std_array = false;

template<typename _Tp, std::size_t _Num>
constexpr bool is_std_array<std::array<_Tp, _Num>> = true;

template<std::size_t _Extent>
struct extent_storage {
    constexpr extent_storage(std::size_t) noexcept {}
    static constexpr std::size_t _M_extent() noexcept { return _Extent; }
};

template<>
struct extent_storage<dynamic_extent> {
    constexpr extent_storage(std::size_t _ext) noexcept : _M_val(_ext) {}
    constexpr std::size_t _M_extent() const noexcept { return _M_val; }
private:
    std::size_t _M_val;
};

template<std::size_t _CurExtent, std::size_t _Offset, std::size_t _Count>
struct subspan_extent {
    static constexpr std::size_t value =
        (_Count == dynamic_extent) ?
            ((_CurExtent == dynamic_extent) ? dynamic_extent : (_CurExtent - _Offset))
            : _Count;
};

// Эмуляция std::to_address (C++20)
template <typename _Tp>
constexpr _Tp* to_address(_Tp* _p) noexcept { return _p; }

template <typename _Ptr,
          typename = std::enable_if_t<!std::is_pointer<_Ptr>::value>>
constexpr auto to_address(const _Ptr& _p) noexcept
  -> decltype(std::addressof(*_p))
{ return std::addressof(*_p); }

// Эмуляция std::contiguous_iterator (C++20)
// Для C++14 проверяем указатели и итераторы стандартных контейнеров с непрерывной памятью
template <typename _It, typename = void>
struct is_contiguous_iterator : std::false_type {};

// Случай 1: указатели всегда являются contiguous
template <typename _Tp>
struct is_contiguous_iterator<_Tp*> : std::true_type {};

// Вспомогательный трейт для проверки, является ли тип итератором std::vector
// Для C++14 используем более простую проверку через наличие типов value_type, pointer и т.д.
template <typename _It, typename = void>
struct is_vector_iterator : std::false_type {};

template <typename _It>
struct is_vector_iterator<_It,
    std::enable_if_t<
        std::is_same<_It, typename std::vector<
            typename std::iterator_traits<_It>::value_type
        >::iterator>::value ||
        std::is_same<_It, typename std::vector<
            typename std::iterator_traits<_It>::value_type
        >::const_iterator>::value
    >>
    : std::true_type {};

// Вспомогательный трейт для проверки, является ли тип итератором std::array
template <typename _It, typename = void>
struct is_array_iterator : std::false_type {};

template <typename _It>
struct is_array_iterator<_It,
    decltype(typename std::array<
        typename std::iterator_traits<_It>::value_type,
        0
    >::iterator())>
    : std::integral_constant<bool,
        std::is_same<_It, typename std::array<
            typename std::iterator_traits<_It>::value_type,
            0
        >::iterator>::value ||
        std::is_same<_It, typename std::array<
            typename std::iterator_traits<_It>::value_type,
            0
        >::const_iterator>::value> {};

// Случай 2: итераторы std::vector (только если это не указатель)
// Для std::vector итератор всегда считается contiguous, так как память гарантированно непрерывна
template <typename _It>
struct is_contiguous_iterator<_It,
    std::enable_if_t<!std::is_pointer<_It>::value && is_vector_iterator<_It>::value>>
    : std::true_type {};

// Случай 3: итераторы std::array (только если это не указатель)
template <typename _It>
struct is_contiguous_iterator<_It,
    std::enable_if_t<!std::is_pointer<_It>::value && is_array_iterator<_It>::value>>
    : std::true_type {};

// Эмуляция std::sized_sentinel_for
// Важно: проверяем не только наличие operator-, но и что результат конвертируется в разностный тип
// Используем void_t паттерн для безопасной проверки существования оператора -
template <typename _It, typename _End, typename = void>
struct is_sized_sentinel_for : std::false_type {};

template <typename _It, typename _End>
struct is_sized_sentinel_for<_It, _End,
    std::enable_if_t<
        std::is_integral<
            decltype(std::declval<_End&>() - std::declval<_It&>())
        >::value &&
        std::is_same<
            decltype(std::declval<_End&>() - std::declval<_It&>()),
            typename std::iterator_traits<_It>::difference_type
        >::value
    >> : std::true_type {};

// Эмуляция remove_cvref_t (C++20)
template<typename _Tp>
using remove_cvref_t = typename std::remove_cv<
    typename std::remove_reference<_Tp>::type
>::type;

// Проверка: есть ли .data() и .size()
template<typename _R, typename = void>
struct has_data_and_size : std::false_type {};

template<typename _R>
struct has_data_and_size<_R,
    decltype(
        void(std::declval<_R&>().data()),
        void(std::declval<_R&>().size())
    )> : std::true_type {};

// Проверка: data() возвращает указатель
template<typename _R, typename = void>
struct data_returns_pointer : std::false_type {};

template<typename _R>
struct data_returns_pointer<_R,
    decltype(void(static_cast<typename std::iterator_traits<
        decltype(std::declval<_R&>().data())
    >::pointer>(std::declval<_R&>().data())))> : std::true_type {};

// Проверка: size() возвращает что-то, конвертируемое в std::size_t
template<typename _R, typename = void>
struct size_returns_integral : std::false_type {};

template<typename _R>
struct size_returns_integral<_R,
    decltype(void(static_cast<std::size_t>(std::declval<_R&>().size())))> : std::true_type {};

// Проверка конвертации типов элементов
template <typename To, typename From>
using is_array_convertible = std::is_convertible<From (*)[], To (*)[]>;

// Проверка: можно ли получить ссылку на элемент из итератора/указателя
// Вызывается как is_compatible_ref<_It, _Type>, где _It - итератор/указатель, _Type - элемент
// Для указателя T* -> проверяем конвертацию T -> ElementType
// Для ссылки T& -> проверяем конвертацию T -> ElementType
// Для итераторов (не указателей) -> проверяем конвертацию iterator_traits::reference в ElementType
template<typename _Iter, typename _ElementType, typename = void>
struct is_compatible_ref : std::false_type {};

// Случай 1: _Iter - это указатель (например, int*)
// Проверяем, конвертируется ли std::remove_pointer_t<_Iter> в _ElementType
template<typename _Iter, typename _ElementType>
struct is_compatible_ref<_Iter, _ElementType,
    std::enable_if_t<std::is_pointer<_Iter>::value>>
    : std::is_convertible<std::remove_pointer_t<_Iter>(*)[], _ElementType(*)[]> {};

// Случай 2: _Iter - это не указатель (итератор контейнера)
// Проверяем, конвертируется ли reference type итератора в ElementType
template<typename _Iter, typename _ElementType>
struct is_compatible_ref<_Iter, _ElementType,
    std::enable_if_t<!std::is_pointer<_Iter>::value &&
                     std::is_class<_Iter>::value>>
    : std::is_convertible<std::remove_reference_t<typename std::iterator_traits<_Iter>::reference>(*)[],
                          _ElementType(*)[]> {};

template<typename _ElementType, std::size_t _SpanExtent, typename _Tp, std::size_t _ArrayExtent>
struct is_compatible_array
    : std::integral_constant<bool,
        (_SpanExtent == dynamic_extent || _ArrayExtent == _SpanExtent) &&
        is_array_convertible<_ElementType, _Tp>::value
> {};

// Проверка совместимости ссылочного типа для range
// Принимает тип указателя (например, int*) и проверяет конвертацию в ElementType*
template<typename _ElementType, typename _PtrType>
struct is_compatible_range_ref
    : std::is_convertible<_PtrType, _ElementType*> {};

// Эмуляция "borrowed_range || is_const" (lifetime safety)
template<typename _Range, typename _ElementType>
struct is_lifetime_safe : std::integral_constant<bool,
    std::is_lvalue_reference<_Range>::value || std::is_const<_ElementType>::value
> {};

// Проверка: data() возвращает указатель, конвертируемый в _ElementType*
template<typename _R, typename _ElementType, typename = void>
struct data_returns_compatible_pointer : std::false_type {};

template<typename _R, typename _ElementType>
struct data_returns_compatible_pointer<_R, _ElementType,
    std::enable_if_t<data_returns_pointer<_R>::value>>
    : std::is_convertible<decltype(std::declval<_R&>().data()), _ElementType*> {};

// Итоговый трейт для range-конструктора
// Проверяем что это не span, не array, не C-массив, и есть .data()/.size()
// Важно: используем data_returns_compatible_pointer который internally проверяет data_returns_pointer
template<typename _Range, typename _ElementType, std::size_t _Extent>
struct is_compatible_range
    : std::integral_constant<bool,
        !is_span<remove_cvref_t<_Range>> &&
        !is_std_array<remove_cvref_t<_Range>> &&
        !std::is_array<remove_cvref_t<_Range>>::value &&
        has_data_and_size<_Range>::value &&
        data_returns_compatible_pointer<_Range, _ElementType>::value &&
        size_returns_integral<_Range>::value &&
        is_lifetime_safe<_Range, _ElementType>::value
    > {};

}  // namespace detail

template <typename _Type, std::size_t _Extent = dynamic_extent>
class span : private detail::extent_storage<_Extent>
{
    using _Base = detail::extent_storage<_Extent>;

public:
    // member types
    using element_type           = _Type;
    using value_type             = std::remove_cv_t<_Type>;
    using size_type              = std::size_t;
    using difference_type        = std::ptrdiff_t;
    using pointer                = _Type*;
    using const_pointer          = const _Type*;
    using reference              = element_type&;
    using const_reference        = const element_type&;
    using iterator               = pointer;
    using const_iterator         = const_pointer;
    using reverse_iterator       = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    // Константы
    static constexpr size_type extent = _Extent;

    // Конструктор по умолчанию
    template <std::size_t E = _Extent,
              std::enable_if_t<E == 0 || E == dynamic_extent, int> = 0>
    constexpr span() noexcept : _Base(0), _M_ptr(nullptr) {}

    // Конструктор: итератор + размер (dynamic_extent -> implicit)
    template <typename _It,
              std::enable_if_t<
                  detail::is_contiguous_iterator<_It>::value &&
                  detail::is_compatible_ref<_It, _Type>::value &&
                  (_Extent == dynamic_extent),
              int> = 0>
    constexpr span(_It _first, size_type _count) noexcept
        : _Base(_count)
        , _M_ptr(_count == 0 ? nullptr : detail::to_address(_first))
    {
        SPAN_ASSERT(_count == 0 || _first != nullptr);
    }

    // Конструктор: итератор + размер (fixed extent -> explicit)
    template <typename _It,
              std::enable_if_t<
                  detail::is_contiguous_iterator<_It>::value &&
                  detail::is_compatible_ref<_It, _Type>::value &&
                  (_Extent != dynamic_extent),
              int> = 0>
    explicit constexpr span(_It _first, size_type _count) noexcept
        : _Base(_count)
        , _M_ptr(_count == 0 ? nullptr : detail::to_address(_first))
    {
        static_assert(_Extent != dynamic_extent, "internal SFINAE guard");
        SPAN_ASSERT(_count == _Extent);
        SPAN_ASSERT(_count == 0 || _first != nullptr);
    }

    // Конструктор: пара итераторов (dynamic_extent)
    template <typename _It, typename _End,
              std::enable_if_t<
                  detail::is_contiguous_iterator<_It>::value &&
                  detail::is_compatible_ref<_It, _Type>::value &&
                  !std::is_convertible<_End, size_type>::value &&
                  detail::is_sized_sentinel_for<_It, _End>::value &&
                  (_Extent == dynamic_extent),
              int> = 0>
    constexpr span(_It _first, _End _last)
        noexcept(noexcept(std::declval<_End&>() - std::declval<_It&>()))
        : _Base(static_cast<size_type>(_last - _first))
        , _M_ptr(detail::to_address(_first))
    {
        SPAN_ASSERT(_first <= _last);
    }

    // Конструктор: пара итераторов (fixed extent)
    template <typename _It, typename _End,
              std::enable_if_t<
                  detail::is_contiguous_iterator<_It>::value &&
                  detail::is_compatible_ref<_It, _Type>::value &&
                  !std::is_convertible<_End, size_type>::value &&
                  detail::is_sized_sentinel_for<_It, _End>::value &&
                  (_Extent != dynamic_extent),
              int> = 0>
    explicit constexpr span(_It _first, _End _last)
        noexcept(noexcept(std::declval<_End&>() - std::declval<_It&>()))
        : _Base(static_cast<size_type>(_last - _first))
        , _M_ptr(detail::to_address(_first))
    {
        SPAN_ASSERT(_first <= _last);
        SPAN_ASSERT(static_cast<size_type>(_last - _first) == _Extent);
    }

    // Конструктор из C-массив
    template <std::size_t _ArrayExtent,
              std::enable_if_t<(_Extent == dynamic_extent || _ArrayExtent == _Extent), int> = 0>
    constexpr span(element_type (&_arr)[_ArrayExtent]) noexcept
        : span(static_cast<pointer>(_arr), _ArrayExtent) {}

    // Конструктор из std::array (mutable)
    template <typename _Tp, std::size_t _ArrayExtent,
              std::enable_if_t<detail::is_compatible_array<_Type, _Extent, _Tp, _ArrayExtent>::value, int> = 0>
    constexpr span(std::array<_Tp, _ArrayExtent>& _arr) noexcept
        : span(static_cast<pointer>(_arr.data()), _ArrayExtent) {}

    // Конструктор из std::array (const)
    template <typename _Tp, std::size_t _ArrayExtent,
              std::enable_if_t<detail::is_compatible_array<_Type, _Extent, const _Tp, _ArrayExtent>::value, int> = 0>
    constexpr span(const std::array<_Tp, _ArrayExtent>& _arr) noexcept
        : span(static_cast<pointer>(_arr.data()), _ArrayExtent) {}

    // Конструктор из контейнера (dynamic_extent)
    template <typename _Range,
              std::enable_if_t<
                  (_Extent == dynamic_extent) &&
                  detail::is_compatible_range<_Range, _Type, _Extent>::value,
              int> = 0>
    constexpr span(_Range&& _range)
        noexcept(noexcept(std::declval<_Range&>().data()) &&
                 noexcept(std::declval<_Range&>().size()))
        : span(static_cast<pointer>(_range.data()),
               static_cast<size_type>(_range.size()))
    {}

    // Конструктор из контейнера (fixed extent)
    template <typename _Range,
              std::enable_if_t<
                  (_Extent != dynamic_extent) &&
                  detail::is_compatible_range<_Range, _Type, _Extent>::value,
              int> = 0>
    explicit constexpr span(_Range&& _range)
        noexcept(noexcept(std::declval<_Range&>().data()) &&
                 noexcept(std::declval<_Range&>().size()))
        : span(static_cast<pointer>(_range.data()),
               static_cast<size_type>(_range.size()))
    {}

    // Конструктор из std::pair<Ptr, Size> (implicit)
    template <typename _Ptr, typename _Size,
              std::enable_if_t<
                  _Extent == dynamic_extent &&
                  std::is_convertible<_Ptr, pointer>::value &&
                  std::is_convertible<_Size, size_type>::value,
              int> = 0>
    constexpr span(const std::pair<_Ptr, _Size>& _p) noexcept
        : span(_p.first, _p.second)
    {}

    // Конструктор из std::pair<Ptr, Size> (explicit)
    template <typename _Ptr, typename _Size,
              std::enable_if_t<
                  _Extent != dynamic_extent &&
                  std::is_convertible<_Ptr, pointer>::value &&
                  std::is_convertible<_Size, size_type>::value,
              int> = 0>
    explicit constexpr span(const std::pair<_Ptr, _Size>& _p) noexcept
        : span(_p.first, _p.second)
    {}

    // Copy constructor (по умолчанию)
    constexpr span(const span&) noexcept = default;

    // Destructor
    ~span() noexcept = default;

    // Implicit copy-constructor from other span
    template <typename _OType, std::size_t _OExtent,
              std::enable_if_t<
                  (_Extent == dynamic_extent || _Extent == _OExtent) &&
                  detail::is_array_convertible<_Type, _OType>::value,
              int> = 0>
    constexpr span(const span<_OType, _OExtent>& _s) noexcept
        : _Base(_s.size()), _M_ptr(_s.data())
    {}

    // Explicit copy-constructor from other span
    template <typename _OType, std::size_t _OExtent,
              std::enable_if_t<
                  (_Extent != dynamic_extent && _OExtent == dynamic_extent) &&
                  detail::is_array_convertible<_Type, _OType>::value,
              int> = 0>
    explicit constexpr span(const span<_OType, _OExtent>& _s) noexcept
        : _Base(_s.size()), _M_ptr(_s.data())
    {}

    // Copy assignment (по умолчанию)
    constexpr span& operator=(const span&) noexcept = default;

    // Template copy assignment
    template <typename _OType, std::size_t _OExtent,
              std::enable_if_t<
                  (_Extent == dynamic_extent || _Extent == _OExtent) &&
                  detail::is_array_convertible<_Type, _OType>::value,
              int> = 0>
    constexpr span& operator=(const span<_OType, _OExtent>& _s) noexcept {
        _M_ptr = _s.data();
        return *this;
    }

    // === Observers ===
    constexpr size_type size() const noexcept
    { return this->_M_extent(); }

    constexpr size_type size_bytes() const noexcept
    { return this->_M_extent() * sizeof(element_type); }

    constexpr bool empty() const noexcept
    { return size() == 0; }

    // === Element access ===
    constexpr reference front() const noexcept {
        SPAN_ASSERT(!empty());
        return *this->_M_ptr;
    }

    constexpr reference back() const noexcept {
        SPAN_ASSERT(!empty());
        return *(this->_M_ptr + (size() - 1));
    }

    constexpr reference operator[](size_type _idx) const noexcept {
        SPAN_ASSERT(_idx < size());
        return *(this->_M_ptr + _idx);
    }

    constexpr pointer data() const noexcept
    { return this->_M_ptr; }

    // === Iterators ===
    constexpr iterator begin() const noexcept { return _M_ptr; }
    constexpr iterator end() const noexcept { return _M_ptr + size(); }
    constexpr reverse_iterator rbegin() const noexcept { return reverse_iterator(this->end()); }
    constexpr reverse_iterator rend() const noexcept { return reverse_iterator(this->begin()); }
    constexpr const_iterator cbegin() const noexcept { return begin(); }
    constexpr const_iterator cend() const noexcept { return end(); }
    constexpr const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    constexpr const_reverse_iterator crend() const noexcept { return rend(); }

    // === Subviews ===
    template<std::size_t _Count>
    constexpr span<element_type, _Count> first() const noexcept {
        static_assert(_Count <= _Extent || _Extent == dynamic_extent, "Count exceeds extent");
        using _Sp = span<element_type, _Count>;
        return _Sp{ this->data(), _Count };
    }

    constexpr span<element_type, dynamic_extent> first(size_type _count) const noexcept {
        SPAN_ASSERT(_count <= size());
        return { this->data(), _count };
    }

    template<std::size_t _Count>
    constexpr span<element_type, _Count> last() const noexcept {
        static_assert(_Count <= _Extent || _Extent == dynamic_extent, "Count exceeds extent");
        using _Sp = span<element_type, _Count>;
        return _Sp{ this->data() + (this->size() - _Count), _Count };
    }

    constexpr span<element_type, dynamic_extent> last(size_type _count) const noexcept {
        SPAN_ASSERT(_count <= size());
        return { this->data() + (this->size() - _count), _count };
    }

    template<std::size_t _Offset, std::size_t _Count = dynamic_extent>
    constexpr span<element_type, detail::subspan_extent<_Extent, _Offset, _Count>::value>
    subspan() const noexcept {
        static_assert(_Offset <= _Extent || _Extent == dynamic_extent, "Offset exceeds extent");
        using result_span = span<element_type, detail::subspan_extent<_Extent, _Offset, _Count>::value>;
        constexpr std::size_t new_count = detail::subspan_extent<_Extent, _Offset, _Count>::value;
        static_assert(new_count == dynamic_extent || new_count <= _Extent, "subspan count exceeds extent");
        return result_span{
            this->data() + _Offset,
            (new_count == dynamic_extent) ? (this->size() - _Offset) : new_count
        };
    }

    constexpr span<element_type, dynamic_extent>
    subspan(size_type _offset, size_type _count = dynamic_extent) const noexcept {
        SPAN_ASSERT(_offset <= this->size());
        if (_count == dynamic_extent) {
            _count = this->size() - _offset;
        } else {
            SPAN_ASSERT(_offset + _count <= this->size());
        }
        return {this->data() + _offset, _count};
    }

    // === Byte conversions (C++14-compatible: using unsigned char instead of std::byte) ===
    template <typename _T = element_type,
              std::enable_if_t<!std::is_same<_T, void>::value, int> = 0>
    constexpr span<const unsigned char, _Extent == dynamic_extent ? dynamic_extent : sizeof(_T) * _Extent>
    as_bytes() const noexcept {
        using byte_span = span<const unsigned char,
            _Extent == dynamic_extent ? dynamic_extent : sizeof(_T) * _Extent>;
        return byte_span{
            reinterpret_cast<const unsigned char*>(this->data()),
            this->size_bytes()
        };
    }

    template <typename _T = element_type,
              std::enable_if_t<!std::is_const<_T>::value && !std::is_same<_T, void>::value, int> = 0>
    constexpr span<unsigned char, _Extent == dynamic_extent ? dynamic_extent : sizeof(_T) * _Extent>
    as_writable_bytes() const noexcept {
        using byte_span = span<unsigned char,
            _Extent == dynamic_extent ? dynamic_extent : sizeof(_T) * _Extent>;
        return byte_span{
            reinterpret_cast<unsigned char*>(this->data()),
            this->size_bytes()
        };
    }

private:
    _Type* _M_ptr = nullptr;
};

} // namespace nostd

// Helper-функции make_span (аналог std::make_span из C++20)
namespace nostd {

// make_span для указателя и размера
template <typename _Tp>
constexpr span<_Tp> make_span(_Tp* _ptr, std::size_t _count) noexcept {
    return span<_Tp>(_ptr, _count);
}

// make_span для пары итераторов
template <typename _It, typename _End>
constexpr auto make_span(_It _first, _End _last)
    noexcept(noexcept(span<decltype(*_first)>(_first, _last)))
    -> decltype(span<decltype(*_first)>(_first, _last)) {
    return span<decltype(*_first)>(_first, _last);
}

// make_span для C-массива
template <typename _Tp, std::size_t _Num>
constexpr span<_Tp, _Num> make_span(_Tp (&_arr)[_Num]) noexcept {
    return span<_Tp, _Num>(_arr);
}

// make_span для std::array (mutable)
template <typename _Tp, std::size_t _Num>
constexpr span<_Tp, _Num> make_span(std::array<_Tp, _Num>& _arr) noexcept {
    return span<_Tp, _Num>(_arr);
}

// make_span для std::array (const)
template <typename _Tp, std::size_t _Num>
constexpr span<const _Tp, _Num> make_span(const std::array<_Tp, _Num>& _arr) noexcept {
    return span<const _Tp, _Num>(_arr);
}

// make_span для span (просто возвращает его)
template <typename _Tp, std::size_t _Num>
constexpr span<_Tp, _Num> make_span(span<_Tp, _Num> _s) noexcept {
    return _s;
}

// make_span для контейнеров с .data() и .size()
template <typename _Range>
constexpr auto make_span(_Range& _range)
    noexcept(noexcept(span<typename std::remove_pointer<
        decltype(_range.data())
    >::type>(_range)))
    -> decltype(span<typename std::remove_pointer<
        decltype(_range.data())
    >::type>(_range)) {
    return span<typename std::remove_pointer<
        decltype(_range.data())
    >::type>(_range);
}

template <typename _Range>
constexpr auto make_span(const _Range& _range)
    noexcept(noexcept(span<const typename std::remove_pointer<
        decltype(_range.data())
    >::type>(_range)))
    -> decltype(span<const typename std::remove_pointer<
        decltype(_range.data())
    >::type>(_range)) {
    return span<const typename std::remove_pointer<
        decltype(_range.data())
    >::type>(_range);
}

} // namespace nostd

namespace std
{
using nostd::span;
}

#endif /* __cplusplus >= 202002L */

#endif /* SPAN_H_ */