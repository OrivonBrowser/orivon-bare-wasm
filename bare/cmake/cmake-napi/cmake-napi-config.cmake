# Takes the place of the package of this name. Some add-ons also describe a build for Node.js, which is never made here: its
# target exists so that the add-on's own CMakeLists.txt reads unchanged, and no Node.js headers are fetched for it.
include_guard(GLOBAL)

function(download_node_headers result)
  set(${result} "" PARENT_SCOPE)
endfunction()

function(add_napi_module result)
  add_library(${result}_unused OBJECT EXCLUDE_FROM_ALL)
  set(${result} ${result}_unused PARENT_SCOPE)
endfunction()
