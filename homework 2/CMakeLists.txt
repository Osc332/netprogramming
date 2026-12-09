cmake_minimum_required(VERSION 3.10)
project(RockPaperScissors)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Для MSVC убираем предупреждения как ошибки и устанавливаем уровень W3
if(MSVC)
    add_compile_options(/W3)
    # Отключаем флаг /WX если он есть
    string(REPLACE "/WX" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    string(REPLACE "/WX" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    string(REPLACE "/WX" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
endif()

# Подпроект с базовым примером
add_subdirectory(basic_example)

# Исполняемые файлы для игры Камень-Ножницы-Бумага
add_executable(rps_server rps_server.cpp)
add_executable(rps_client rps_client.cpp)

# Указываем путь к заголовочным файлам
target_include_directories(rps_server PRIVATE ${CMAKE_SOURCE_DIR})
target_include_directories(rps_client PRIVATE ${CMAKE_SOURCE_DIR})