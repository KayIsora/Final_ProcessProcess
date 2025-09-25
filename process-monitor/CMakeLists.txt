cmake_minimum_required(VERSION 3.10)
project(process_monitor C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# -------- Get kernel headers path --------
execute_process(
  COMMAND uname -r
  OUTPUT_VARIABLE KERNEL_RELEASE
  OUTPUT_STRIP_TRAILING_WHITESPACE
)
set(KDIR /lib/modules/${KERNEL_RELEASE}/build)

# -------- Kernel module (out-of-tree) --------
# my_driver.ko is generated inside source kernel/ directory by Kbuild
add_custom_command(
  OUTPUT ${CMAKE_SOURCE_DIR}/kernel/my_driver.ko
  COMMAND ${CMAKE_MAKE_PROGRAM} -C ${KDIR} M=${CMAKE_SOURCE_DIR}/kernel modules
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/kernel
  DEPENDS ${CMAKE_SOURCE_DIR}/kernel/my_driver.c ${CMAKE_SOURCE_DIR}/kernel/Makefile
  COMMENT "Building kernel module my_driver.ko with headers: ${KDIR}"
)
add_custom_target(kernel ALL DEPENDS ${CMAKE_SOURCE_DIR}/kernel/my_driver.ko)

# Also copy .ko into build/bin for convenience
add_custom_command(
  TARGET kernel POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/bin
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          ${CMAKE_SOURCE_DIR}/kernel/my_driver.ko
          ${CMAKE_BINARY_DIR}/bin/my_driver.ko
)

# -------- Userspace VTS daemon --------
file(GLOB VTS_SRC
    ${CMAKE_SOURCE_DIR}/userspace/vts/*.c
)
add_executable(vts ${VTS_SRC})
target_include_directories(vts PRIVATE ${CMAKE_SOURCE_DIR}/userspace/vts)
target_link_libraries(vts pthread)

# -------- CLI client --------
add_executable(system-monitor cli/system_monitor.c)

# -------- Install rules --------
install(TARGETS vts system-monitor RUNTIME DESTINATION bin)
install(FILES userspace/vts/vts_config.xml DESTINATION etc)
install(FILES ${CMAKE_SOURCE_DIR}/kernel/my_driver.ko DESTINATION lib OPTIONAL)
