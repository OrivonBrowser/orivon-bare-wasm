# bare_wasm_more, in more/bare.wasm: the objects and the link of bare_wasm, so that nothing is compiled twice and nothing about the first program changes, with the
# add-ons of the pack BW_MORE linked in after them.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${BW_MORE}/addons.json")

add_executable(bare_wasm_more)
target_sources(bare_wasm_more PRIVATE $<TARGET_OBJECTS:bare_wasm_executable>)

foreach(property LINK_LIBRARIES LINK_OPTIONS)
  get_target_property(value bare_wasm_executable ${property})
  set_property(TARGET bare_wasm_more PROPERTY ${property} "${value}")
endforeach()

set_target_properties(bare_wasm_more PROPERTIES
  LINKER_LANGUAGE CXX
  OUTPUT_NAME bare
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/more"
)

link_bare_modules(
  bare_wasm_more
  FROM "${BW_MORE}/addons.json"
  WORKING_DIRECTORY "${BW_SRC}"
)
