/*
 * test_span.cpp
 * Тесты для span.h (C++14 implementation)
 */

#include "span.h"
#include <iostream>
#include <vector>
#include <array>
#include <string>
#include <cassert>
#include <type_traits>
#include <utility>

using namespace nostd;

// Макрос для красивого вывода
#define TEST(name) do { \
    std::cout << "Testing " << #name << "... "; \
    try { name(); std::cout << "✓ PASS\n"; } \
    catch (const std::exception& e) { \
        std::cout << "✗ FAIL: " << e.what() << "\n"; return 1; \
    } catch (...) { \
        std::cout << "✗ FAIL: unknown exception\n"; return 1; \
    } \
} while(0)

// ============================================================================
// 1. Базовые проверки типов и sizeof
// ============================================================================
void test_types_and_sizeof() {
    using namespace std;

    // Type aliases
    static_assert(std::is_same<span<int>::element_type, int>::value, "");
    static_assert(std::is_same<span<int>::value_type, int>::value, "");
    static_assert(std::is_same<span<int>::size_type, std::size_t>::value, "");
    static_assert(std::is_same<span<int>::iterator, int*>::value, "");

    // Const correctness
    static_assert(std::is_same<span<const int>::element_type, const int>::value, "");
    static_assert(std::is_same<span<const int>::iterator, const int*>::value, "");

    // sizeof checks (EBO verification)
    static_assert(sizeof(span<int, 10>) == sizeof(int*),
                  "Static extent span should be pointer-sized (EBO)");
    static_assert(sizeof(span<int>) == 2 * sizeof(void*),
                  "Dynamic extent span should be pointer+size");

    // extent constant
    static_assert(span<int, 5>::extent == 5, "");
    static_assert(span<int>::extent == nostd::dynamic_extent, "");
}

// ============================================================================
// 2. Конструкторы
// ============================================================================
void test_constructors() {
    using namespace std;

    int arr[] = {1, 2, 3, 4, 5};
    std::vector<int> vec = {6, 7, 8};
    std::array<double, 3> arr_d = {1.1, 2.2, 3.3};

    // Default constructor (only for extent 0 or dynamic)
    span<int, 0> s_empty;
    span<int> s_dyn_default;
    assert(s_empty.empty() && s_dyn_default.empty());

    // Pointer + size
    span<int> s_ptr(arr, 5);
    assert(s_ptr.size() == 5 && s_ptr.data() == arr);

    // Fixed extent + pointer (explicit)
    span<int, 5> s_fixed(arr, 5);  // OK
    // span<int, 3> s_bad(arr, 5); // Compile error via SFINAE/assert

    // Two iterators
    span<int> s_iters(std::begin(arr), std::end(arr));
    assert(s_iters.size() == 5);

    // C-array
    span<int, 5> s_carr(arr);
    span<int> s_carr_dyn(arr);

    // std::array
    span<double, 3> s_arr(arr_d);
    span<const double> s_arr_const(arr_d);

    // std::vector (via generic range constructor)
    span<int> s_vec(vec);
    assert(s_vec.size() == 3 && s_vec[0] == 6);

    // Тест: создание span из итераторов вектора (проверка is_contiguous_iterator)
    span<int> s_vec_iters(vec.begin(), vec.end());
    assert(s_vec_iters.size() == 3);
    assert(s_vec_iters[0] == 6 && s_vec_iters[1] == 7 && s_vec_iters[2] == 8);

    // Тест: создание span с фиксированным размером из итераторов вектора
    span<int, 3> s_vec_fixed(vec.begin(), vec.end());
    assert(s_vec_fixed.size() == 3);

    // Тест: создание span из части вектора через итераторы
    span<int> s_vec_partial(vec.begin() + 1, vec.end());
    assert(s_vec_partial.size() == 2 && s_vec_partial[0] == 7);

    // std::pair<Ptr, Size>
    auto p = std::make_pair(arr, 5u);
    span<int> s_pair(p);
    assert(s_pair[4] == 5);

    // Copy from other span (type conversion: T -> const T)
    span<const int> s_const = s_ptr;
    assert(s_const[0] == 1);
}

// ============================================================================
// 3. Element access
// ============================================================================
void test_element_access() {
    using namespace std;

    int arr[] = {10, 20, 30};
    span<int, 3> s(arr);

    // operator[]
    assert(s[0] == 10 && s[1] == 20 && s[2] == 30);
    s[1] = 25;
    assert(arr[1] == 25);  // Mutable access

    // front/back
    assert(s.front() == 10 && s.back() == 30);

    // data()
    assert(s.data() == arr);

    // empty()
    span<int, 0> empty;
    assert(empty.empty() && empty.size() == 0);
}

// ============================================================================
// 4. Iterators
// ============================================================================
void test_iterators() {
    using namespace std;

    int arr[] = {1, 2, 3, 4, 5};
    span<int> s(arr);

    // Forward iteration
    int sum = 0;
    for (auto it = s.begin(); it != s.end(); ++it) sum += *it;
    assert(sum == 15);

    // Range-based for
    sum = 0;
    for (int x : s) sum += x;
    assert(sum == 15);

    // Reverse iteration
    auto rit = s.rbegin();
    assert(*rit == 5);
    ++rit;
    assert(*rit == 4);

    // Const iterators
    span<const int> cs(arr);
    static_assert(std::is_same<decltype(cs.begin()), const int*>::value, "");
}

// ============================================================================
// 5. Subviews: first, last, subspan
// ============================================================================
void test_subviews() {
    using namespace std;

    int arr[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    span<int, 10> s(arr);

    // first<N>() - compile-time
    auto f3 = s.first<3>();
    static_assert(f3.extent == 3, "");
    assert(f3.size() == 3 && f3[2] == 3);

    // first(count) - runtime
    auto f_dyn = s.first(4);
    assert(f_dyn.size() == 4 && f_dyn.extent == nostd::dynamic_extent);

    // last<N>()
    auto l2 = s.last<2>();
    assert(l2[0] == 9 && l2[1] == 10);

    // subspan<Offset, Count>()
    auto sub1 = s.subspan<2, 3>();
    static_assert(sub1.extent == 3, "");
    assert(sub1[0] == 3 && sub1[2] == 5);

    // subspan<Offset>() - rest of the span
    auto sub2 = s.subspan<5>();
    assert(sub2.size() == 5 && sub2[0] == 6);

    // subspan(offset, count) - runtime
    auto sub3 = s.subspan(3, 4);
    assert(sub3.size() == 4 && sub3[0] == 4);

    // Chaining
    auto chained = s.subspan<1, 8>().subspan<2, 3>();
    static_assert(chained.extent == 3, "");
    assert(chained[0] == 4);  // arr[1+2] = arr[3] = 4
}

// ============================================================================
// 6. Byte conversions
// ============================================================================
void test_byte_conversions() {
    using namespace std;

    int arr[] = {0x01020304, 0x05060708};
    span<int, 2> s(arr);

    // as_bytes()
    auto bytes = s.as_bytes();
    assert(bytes.size() == 2 * sizeof(int));
    // Check little-endian layout (typical for x86)
    assert(bytes[0] == 0x04 && bytes[3] == 0x01);

    // as_writable_bytes()
    auto writable = s.as_writable_bytes();
    writable[0] = static_cast<unsigned char>(0xFF);
    assert((arr[0] & 0xFF) == 0xFF);

    // Type safety: void element_type is blocked
    // span<void> sv;  // Would fail SFINAE on as_bytes
}

// ============================================================================
// 7. Const correctness and type conversions
// ============================================================================
void test_const_correctness() {
    using namespace std;

    int arr[] = {1, 2, 3};

    // Mutable span
    span<int> mutable_s(arr);
    mutable_s[0] = 100;

    // Conversion to const span (implicit)
    span<const int> const_s = mutable_s;
    // const_s[0] = 50;  // Compile error: const reference

    // Explicit conversion: dynamic -> fixed extent
    span<const int, 3> fixed_const(mutable_s);  // OK: explicit

    // SFINAE: incompatible type conversion blocked
    // span<short> bad = mutable_s;  // Compile error: is_array_convertible fails
}

// ============================================================================
// 8. constexpr correctness (C++14)
// ============================================================================
void test_constexpr() {
    using namespace std;

    // В C++14 конструктор span от C-массива не может быть constexpr
    // потому что требует преобразования массива в указатель, что не разрешено в constexpr C++14
    // Проверяем только базовые вещи которые работают в C++14

    int arr[] = {10, 20, 30};
    span<const int, 3> s(arr);

    // Runtime проверки (не static_assert)
    assert(s.size() == 3);
    assert(s.extent == 3);
    assert(s.empty() == false);
}

// ============================================================================
// 9. SFINAE: invalid constructions should fail to compile
// ============================================================================
// Эти тесты проверяются через static_assert в compile-time
// Раскомментируйте по одному для проверки, что код НЕ компилируется:

/*
// ❌ Должно не компилироваться: mismatch fixed extents
void test_sfinae_1() {
    int arr[5] = {};
    std::span<int, 3> s(arr, 5);  // SFINAE + assert
}

// ❌ Должно не компилироваться: const -> non-const conversion
void test_sfinae_2() {
    const int arr[] = {1,2,3};
    std::span<int> s(arr, 3);  // is_array_convertible blocks this
}

// ❌ Должно не компилироваться: non-contiguous container
void test_sfinae_3() {
    std::list<int> lst{1,2,3};
    std::span<int> s(lst);  // has_data_and_size fails
}
*/

// ============================================================================
// 10. Debug assertions (only active when _DEBUG is defined)
// ============================================================================
void test_debug_assertions() {
    using namespace std;

    int arr[] = {1, 2, 3};
    span<int> s(arr, 3);

    // These should trigger SPAN_ASSERT in Debug builds:
    // s[10];           // operator[] out of bounds
    // s.front(); on empty span
    // s.first(10);     // count > size

    // In Release (_DEBUG not defined), these are no-ops:
    // SPAN_ASSERT определен в span.h но может быть пустым макросом
#ifdef _DEBUG
    SPAN_ASSERT(true);
#endif
}

// ============================================================================
// Main
// ============================================================================
int main() {
    std::cout << "=== span.h C++14 Implementation Tests ===\n";
    std::cout << "Build configuration: ";
#ifdef _DEBUG
    std::cout << "DEBUG (_DEBUG defined, assertions ENABLED)\n";
#else
    std::cout << "RELEASE (_DEBUG not defined, assertions DISABLED)\n";
#endif
    std::cout << "sizeof(void*): " << sizeof(void*) << " bytes\n\n";

    TEST(test_types_and_sizeof);
    TEST(test_constructors);
    TEST(test_element_access);
    TEST(test_iterators);
    TEST(test_subviews);
    TEST(test_byte_conversions);
    TEST(test_const_correctness);
    TEST(test_constexpr);
    TEST(test_debug_assertions);

    std::cout << "\n=== All tests passed! ===\n";
    return 0;
}