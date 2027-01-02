# bare_wasm_more, in more/bare.wasm: the objects and the link of bare_wasm, so that nothing is compiled twice and nothing about the first program changes, with the
# add-ons of the pack BW_MORE linked in after them.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${BW_MORE}/addons.json")

# bare_wasm_more_<name> is the same with the add-ons of the pack's addons.<name>.json alone, in more/<name>/bare.wasm.
function(bw_more target addons folder)
  add_executable(${target})
  target_sources(${target} PRIVATE $<TARGET_OBJECTS:bare_wasm_executable>)

  foreach(property LINK_LIBRARIES LINK_OPTIONS)
    get_target_property(value bare_wasm_executable ${property})
    set_property(TARGET ${target} PROPERTY ${property} "${value}")
  endforeach()

  set_target_properties(${target} PROPERTIES
    LINKER_LANGUAGE CXX
    OUTPUT_NAME bare
    RUNTIME_OUTPUT_DIRECTORY "${folder}"
  )

  link_bare_modules(
    ${target}
    FROM "${addons}"
    WORKING_DIRECTORY "${BW_SRC}"
  )
endfunction()

bw_more(bare_wasm_more "${BW_MORE}/addons.json" "${CMAKE_CURRENT_BINARY_DIR}/more")

file(GLOB subsets CONFIGURE_DEPENDS "${BW_MORE}/addons.*.json")
foreach(file IN LISTS subsets)
  string(REGEX REPLACE "^.*/addons\\.(.*)\\.json$" "\\1" name "${file}")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
  bw_more(bare_wasm_more_${name} "${file}" "${CMAKE_CURRENT_BINARY_DIR}/more-${name}")
endforeach()
