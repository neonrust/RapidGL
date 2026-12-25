# Copyright (C) 2022 Tomasz Gałaj

set(DEMO_NAME "zig01")

# Add source files
set(SOURCE_FILES_EXE
	grid_crawler_controls.cpp
	grid_map.cpp
	grid_pos.cpp
	main.cpp
	scene_loader.cpp
	zig_scene.cpp
	zigapp.cpp
	zigapp_debug_draw.cpp
	zigapp_ui.cpp
)

# files that use C++26 reflection (-freflection)
set(REFLECTION_SRC
	zigapp.cpp
)

# Add header files
set(HEADER_FILES_EXE
	formatters_grid.h
	grid_crawler_controls.h
	grid_map.h
	grid_pos.h
	scene_loader.h
	zig_scene.h
	zigapp.h
)


file(GLOB_RECURSE SHADER_FILES
	${CMAKE_CURRENT_SOURCE_DIR}/*.frag
	${CMAKE_CURRENT_SOURCE_DIR}/*.vert
	${CMAKE_CURRENT_SOURCE_DIR}/*.comp
	${CMAKE_CURRENT_SOURCE_DIR}/*.glh
)
set(SHADER_FILES
	# nothing, currently
)

# Define the executable
add_executable(${DEMO_NAME} ${HEADER_FILES_EXE} ${SOURCE_FILES_EXE})

set_property(SOURCE ${REFLECTION_SRC} APPEND PROPERTY COMPILE_OPTIONS -freflection)

# If the debug configuration pass the _DEBUG define to the compiler
target_compile_definitions(${DEMO_NAME} PRIVATE $<$<CONFIG:Debug>:_DEBUG>)

# Define the include DIRs
get_target_property(CORE_LIB_INCLUDE ${CORE_LIB_NAME} INCLUDE_DIRECTORIES)

target_include_directories(${DEMO_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(${DEMO_NAME} PRIVATE ${CORE_LIB_INCLUDE})

# Define the link libraries
target_link_libraries(${DEMO_NAME} ${CORE_LIB_NAME})

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "sources" FILES ${SOURCE_FILES_EXE})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "headers" FILES ${HEADER_FILES_EXE})

add_custom_target(Shaders
	SOURCES
	${SHADER_FILES}
)
