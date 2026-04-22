# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "D:/esp32_idf/components/bootloader/subproject")
  file(MAKE_DIRECTORY "D:/esp32_idf/components/bootloader/subproject")
endif()
file(MAKE_DIRECTORY
  "D:/MY_Desk/esp32/Twatch/TWatch_MY/build_codex_bma423/bootloader"
  "D:/MY_Desk/esp32/Twatch/TWatch_MY/build_codex_bma423/bootloader-prefix"
  "D:/MY_Desk/esp32/Twatch/TWatch_MY/build_codex_bma423/bootloader-prefix/tmp"
  "D:/MY_Desk/esp32/Twatch/TWatch_MY/build_codex_bma423/bootloader-prefix/src/bootloader-stamp"
  "D:/MY_Desk/esp32/Twatch/TWatch_MY/build_codex_bma423/bootloader-prefix/src"
  "D:/MY_Desk/esp32/Twatch/TWatch_MY/build_codex_bma423/bootloader-prefix/src/bootloader-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "D:/MY_Desk/esp32/Twatch/TWatch_MY/build_codex_bma423/bootloader-prefix/src/bootloader-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "D:/MY_Desk/esp32/Twatch/TWatch_MY/build_codex_bma423/bootloader-prefix/src/bootloader-stamp${cfgdir}") # cfgdir has leading slash
endif()
