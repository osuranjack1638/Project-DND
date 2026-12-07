cmake_minimum_required(VERSION 3.16)
project(ProjectDND LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)

add_executable(ProjectDND
    src/main.cpp
    src/config/config.cpp
    src/http/httpUtils.cpp
    src/supabase/supabaseClient.cpp
    src/routes/routes.cpp
    src/routes/authRoutes.cpp
    src/routes/playerRoutes.cpp
    src/routes/turnRoutes.cpp
    src/routes/logRoutes.cpp
    src/routes/actionRoutes.cpp
    src/auth/passwordHash.cpp
    src/auth/sessionManager.cpp
    src/json/jsonParser.cpp
    src/events/eventsManager.cpp
    src/log/logManager.cpp
    src/game/gameManager.cpp
)

target_include_directories(ProjectDND PRIVATE src)

target_link_libraries(ProjectDND PRIVATE OpenSSL::Crypto)
target_link_libraries(ProjectDND PRIVATE Threads::Threads)