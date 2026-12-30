cmake_minimum_required(VERSION 3.24)
project(FluidSmokeDynamics LANGUAGES C CXX RC)

set(VISE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/vise" CACHE PATH "Folder with the VISE source (not included here)")
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
add_compile_options(/utf-8)
add_link_options(/MAP) # to look up crash addresses

# Some copies of the SDK have names masked as "[REDACTED]", which does not compile.
# Build from a copy where the mask is an ordinary identifier. The mod uses none of the masked names.
function(unmask FROM TO)
    file(GLOB HEADERS "${FROM}/*.h" "${FROM}/*.hpp")
    foreach(H IN LISTS HEADERS)
        get_filename_component(N "${H}" NAME)
        string(REPLACE "[REDACTED]" "MASKED" N "${N}")
        file(READ "${H}" T)
        string(REPLACE "[REDACTED]" "MASKED" T "${T}")
        # Two lead-character helpers in vise_game.hpp end up with the same name. The mod uses neither;
        # rename the second so the header compiles.
        if(N STREQUAL "vise_game.hpp")
            string(REPLACE "kPersCharMASKED = 0xD058819Fu" "kPersCharMASKED2 = 0xD058819Fu" T "${T}")
            string(FIND "${T}" "bool is_MASKED(" AT REVERSE)
            string(SUBSTRING "${T}" 0 ${AT} HEAD)
            string(SUBSTRING "${T}" ${AT} -1 TAIL)
            string(REPLACE "bool is_MASKED(" "bool is_MASKED2(" TAIL "${TAIL}")
            set(T "${HEAD}${TAIL}")
        endif()
        file(CONFIGURE OUTPUT "${TO}/${N}" CONTENT "${T}" @ONLY)
    endforeach()
endfunction()
set(SDK "${CMAKE_BINARY_DIR}/sdk")
unmask("${VISE_ROOT}/sdk/include" "${SDK}")

# Shaders: one header per pass.
file(GLOB KITS "C:/Program Files (x86)/Windows Kits/10/bin/10.*/x64")
list(SORT KITS COMPARE NATURAL ORDER DESCENDING)
find_program(DXC dxc PATHS ${KITS} NO_DEFAULT_PATH REQUIRED)
set(PASSES Advect Curl Confine Diverge Clear1 Jacobi Project Predict Transport TrailStep OccTrail OccFine Noise Light Ambient MarchCS Compose ComposeOut Irr MarchFx Lit Deband HazeStep LightT GlowMeasure GlowVol RealFit RealVol Cast HotMap WallMap LightN CarSee CarTop CarHull CarDist SunFit SunFade)
# The fluid passes once more, for the small box around the car.
set(NEAR_PASSES Advect Curl Confine Diverge Clear1 Jacobi Project Predict Transport Guide GaugeV GaugeM)
set(GEN "${CMAKE_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${GEN}")
set(ALL_INCLUDES "")
foreach(P ${PASSES})
    add_custom_command(OUTPUT "${GEN}/${P}.h" DEPENDS src/smoke.hlsl src/lamps.hlsl src/sun.hlsl VERBATIM
        COMMAND "${DXC}" -nologo -T cs_6_0 -O3 -E ${P} -Fh "${GEN}/${P}.h" -Vn g_${P} "${CMAKE_CURRENT_SOURCE_DIR}/src/smoke.hlsl")
    list(APPEND HEADERS "${GEN}/${P}.h")
    string(APPEND ALL_INCLUDES "#include \"${P}.h\"\n")
endforeach()
foreach(P ${NEAR_PASSES})
    add_custom_command(OUTPUT "${GEN}/Near${P}.h" DEPENDS src/smoke.hlsl src/lamps.hlsl src/sun.hlsl VERBATIM
        COMMAND "${DXC}" -nologo -T cs_6_0 -O3 -D NEAR=1 -E ${P} -Fh "${GEN}/Near${P}.h" -Vn g_Near${P} "${CMAKE_CURRENT_SOURCE_DIR}/src/smoke.hlsl")
    list(APPEND HEADERS "${GEN}/Near${P}.h")
    string(APPEND ALL_INCLUDES "#include \"Near${P}.h\"\n")
endforeach()
file(CONFIGURE OUTPUT "${GEN}/shaders.h" CONTENT "${ALL_INCLUDES}")
add_custom_target(shaders DEPENDS ${HEADERS})

# Windows' Properties, Details. The number itself stands in src/version.hpp.
function(version_details TARGET FILE)
    target_sources(${TARGET} PRIVATE src/version.rc)
    set_property(TARGET ${TARGET} APPEND PROPERTY COMPILE_DEFINITIONS "$<$<COMPILE_LANGUAGE:RC>:SMOKE_FILE=\"${FILE}.asi\">" "$<$<COMPILE_LANGUAGE:RC>:SMOKE_ABOUT=\"${FILE}\">")
endfunction()

add_library(minhook STATIC src/minhook/src/buffer.c src/minhook/src/hook.c src/minhook/src/trampoline.c src/minhook/src/hde/hde64.c)

function(smoke_plugin NAME)
    add_library(${NAME} MODULE src/module.cpp)
    add_dependencies(${NAME} shaders)
    target_compile_options(${NAME} PRIVATE /EHa)
    target_include_directories(${NAME} PRIVATE "${GEN}" "${SDK}")
    target_link_libraries(${NAME} PRIVATE minhook dxguid user32 psapi)
    set_target_properties(${NAME} PROPERTIES PREFIX "" SUFFIX ".asi")
endfunction()
smoke_plugin(fluid_smoke)
set_target_properties(fluid_smoke PROPERTIES OUTPUT_NAME "Fluid Smoke Dynamics")
version_details(fluid_smoke "Fluid Smoke Dynamics")

# The menu pages.
add_library(fluid_smoke_menu MODULE menu/menu.cpp)
target_link_libraries(fluid_smoke_menu PRIVATE dinput8 dxguid gdiplus gdi32 user32 xinput9_1_0)
target_compile_options(fluid_smoke_menu PRIVATE /EHsc /W4)
target_include_directories(fluid_smoke_menu PRIVATE src "${SDK}")
set_target_properties(fluid_smoke_menu PROPERTIES PREFIX "" SUFFIX ".asi" OUTPUT_NAME "Fluid Smoke Dynamics Menu")
version_details(fluid_smoke_menu "Fluid Smoke Dynamics Menu")


enable_testing()
foreach(test tests navigation_test)
    add_executable(${test} menu/${test}.cpp)
    target_compile_options(${test} PRIVATE /EHsc /UNDEBUG)
    add_test(NAME ${test} COMMAND ${test} WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endforeach()
