# Helpers for applications and examples that link against VulkGraph.
include_guard(GLOBAL)

function(_vulkgraph_app_print MSG)
  if(COMMAND print_info)
    print_info("${MSG}" "92")
  else()
    message(STATUS "${MSG}")
  endif()
endfunction()

function(add_vulkgraph_app TARGET_NAME)
  set(options)
  set(one_value_args
    ASSET_DIR
    OUTPUT_DIR
    OUTPUT_NAME
    WORKING_DIRECTORY
  )
  set(multi_value_args
    SOURCES
    HEADERS
    LIBRARIES
    INCLUDE_DIRS
    COMPILE_DEFINITIONS
  )

  cmake_parse_arguments(VULKGRAPH_APP
    "${options}"
    "${one_value_args}"
    "${multi_value_args}"
    ${ARGN}
  )

  if(VULKGRAPH_APP_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR
      "add_vulkgraph_app(${TARGET_NAME}) received unknown arguments: "
      "${VULKGRAPH_APP_UNPARSED_ARGUMENTS}"
    )
  endif()

  if(NOT VULKGRAPH_APP_SOURCES)
    file(GLOB_RECURSE VULKGRAPH_APP_SOURCES
      CONFIGURE_DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
      "${CMAKE_CURRENT_SOURCE_DIR}/*.cc"
      "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
      "${CMAKE_CURRENT_SOURCE_DIR}/*.cxx"
    )
  endif()

  if(NOT VULKGRAPH_APP_HEADERS)
    file(GLOB_RECURSE VULKGRAPH_APP_HEADERS
      CONFIGURE_DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
      "${CMAKE_CURRENT_SOURCE_DIR}/*.hh"
      "${CMAKE_CURRENT_SOURCE_DIR}/*.hpp"
      "${CMAKE_CURRENT_SOURCE_DIR}/*.hxx"
    )
  endif()

  if(NOT VULKGRAPH_APP_SOURCES)
    message(FATAL_ERROR "add_vulkgraph_app(${TARGET_NAME}) requires at least one source file")
  endif()

  include("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CompilerSetup.cmake")

  if(ANDROID AND CMAKE_CROSSCOMPILING AND WINDOW_BACKEND STREQUAL "SDL3")
    add_library(${TARGET_NAME} SHARED ${VULKGRAPH_APP_SOURCES} ${VULKGRAPH_APP_HEADERS})
    target_compile_definitions(${TARGET_NAME} PRIVATE VULKGRAPH_SDL_ACTIVITY=1)
  else()
    add_executable(${TARGET_NAME} ${VULKGRAPH_APP_SOURCES} ${VULKGRAPH_APP_HEADERS})
  endif()
  target_link_libraries(${TARGET_NAME} PRIVATE vulkgraph::vulkgraph ${VULKGRAPH_APP_LIBRARIES})

  if(VULKGRAPH_APP_INCLUDE_DIRS)
    target_include_directories(${TARGET_NAME} PRIVATE ${VULKGRAPH_APP_INCLUDE_DIRS})
  endif()

  if(VULKGRAPH_APP_COMPILE_DEFINITIONS)
    target_compile_definitions(${TARGET_NAME} PRIVATE ${VULKGRAPH_APP_COMPILE_DEFINITIONS})
  endif()

  if(VULKGRAPH_APP_OUTPUT_NAME)
    set_target_properties(${TARGET_NAME} PROPERTIES
      OUTPUT_NAME ${VULKGRAPH_APP_OUTPUT_NAME}
    )
  endif()

  if(VULKGRAPH_APP_OUTPUT_DIR AND IS_ABSOLUTE "${VULKGRAPH_APP_OUTPUT_DIR}")
    set(app_output_dir "${VULKGRAPH_APP_OUTPUT_DIR}")
  elseif(VULKGRAPH_APP_OUTPUT_DIR)
    set(app_output_dir "${CMAKE_BINARY_DIR}/${VULKGRAPH_APP_OUTPUT_DIR}")
  elseif(CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    set(app_output_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${TARGET_NAME}")
  else()
    set(app_output_dir "${CMAKE_BINARY_DIR}/bin/${TARGET_NAME}")
  endif()

  if(VULKGRAPH_APP_WORKING_DIRECTORY AND IS_ABSOLUTE "${VULKGRAPH_APP_WORKING_DIRECTORY}")
    set(app_working_dir "${VULKGRAPH_APP_WORKING_DIRECTORY}")
  elseif(VULKGRAPH_APP_WORKING_DIRECTORY)
    set(app_working_dir "${CMAKE_BINARY_DIR}/${VULKGRAPH_APP_WORKING_DIRECTORY}")
  else()
    set(app_working_dir "${app_output_dir}")
  endif()

  set_target_properties(${TARGET_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${app_output_dir}"
    LIBRARY_OUTPUT_DIRECTORY "${app_output_dir}"
    VS_DEBUGGER_WORKING_DIRECTORY "${app_working_dir}"
  )

  foreach(config_type ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER "${config_type}" config_type_upper)
    set_target_properties(${TARGET_NAME} PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY_${config_type_upper} "${app_output_dir}"
      LIBRARY_OUTPUT_DIRECTORY_${config_type_upper} "${app_output_dir}"
    )
  endforeach()

  if(WIN32)
    get_target_property(vulkgraph_library_type vulkgraph::vulkgraph TYPE)
    if(vulkgraph_library_type STREQUAL "SHARED_LIBRARY")
      add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "$<TARGET_RUNTIME_DLLS:${TARGET_NAME}>" "$<TARGET_FILE_DIR:${TARGET_NAME}>"
        COMMAND_EXPAND_LISTS
        VERBATIM
      )
    endif()
  endif()

  set(app_asset_dir_explicit FALSE)
  if(VULKGRAPH_APP_ASSET_DIR)
    set(app_asset_dir_explicit TRUE)
    if(IS_ABSOLUTE "${VULKGRAPH_APP_ASSET_DIR}")
      set(app_asset_dir "${VULKGRAPH_APP_ASSET_DIR}")
    else()
      set(app_asset_dir "${CMAKE_CURRENT_SOURCE_DIR}/${VULKGRAPH_APP_ASSET_DIR}")
    endif()
  else()
    set(app_asset_dir "${CMAKE_CURRENT_SOURCE_DIR}/assets")
  endif()

  if(EXISTS "${app_asset_dir}")
    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${app_asset_dir}"
        "$<TARGET_FILE_DIR:${TARGET_NAME}>/assets"
      COMMENT "Copying assets for ${TARGET_NAME}"
      VERBATIM
    )
  elseif(app_asset_dir_explicit)
    message(WARNING
      "add_vulkgraph_app(${TARGET_NAME}) asset directory does not exist: "
      "${app_asset_dir}"
    )
  endif()

  _vulkgraph_app_print("  -- Adding VulkGraph app: ${TARGET_NAME} -> ${app_output_dir}\n")
endfunction()
