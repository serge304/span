cmake_minimum_required(VERSION 3.10)
project(span_test LANGUAGES CXX)

# Стандарт C++14
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Опции сборки
option(SPAN_ENABLE_TESTS "Build and run tests" ON)
option(SPAN_PEDANTIC "Enable pedantic warnings" OFF)

# Флаги компилятора
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
    if(SPAN_PEDANTIC)
        add_compile_options(-Werror -Wconversion -Wsign-conversion)
    endif()
    # Оптимизации для Release
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3 -DNDEBUG")
    # Отладка: определяем _DEBUG (как в вашем проекте)
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -D_DEBUG")
elseif(MSVC)
    add_compile_options(/W4)
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /O2 /DNDEBUG")
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /Zi /D_DEBUG")
endif()

# Исполняемый файл тестов
if(SPAN_ENABLE_TESTS)
    add_executable(test_span test_span.cpp Points.cpp)
    
    # Линковка не требуется (span.h — header-only)
    target_include_directories(test_span PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    
    # Для GCC/Clang: подавить предупреждения о расширениях в заголовках
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_span PRIVATE -Wno-gnu-zero-variadic-macro-arguments)
    endif()
    
    # Регистрация в CTest
    enable_testing()
    add_test(NAME span_tests COMMAND test_span)
    
    # Вывод сообщения
    message(STATUS "Tests enabled. Build type: ${CMAKE_BUILD_TYPE}")
    message(STATUS "  Debug:   _DEBUG defined, assertions enabled")
    message(STATUS "  Release: NDEBUG defined, assertions disabled")
endif()