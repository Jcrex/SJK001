cmake_minimum_required(VERSION 3.16)
project(rescue_drone CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra -Wpedantic)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(std_srvs REQUIRED)
find_package(as2_core REQUIRED)
find_package(as2_msgs REQUIRED)
find_package(as2_motion_reference_handlers REQUIRED)
# OpenCV de C++ del contenedor: 4.5.4 (el clasificador Haar es el mismo fichero que en 4.5.5).
find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs objdetect)

# Biblioteca sin ROS: se prueba sin simulador.
add_library(rescue_vision
  src/segmentacion.cpp
  src/caras.cpp
  src/registro.cpp
  src/percepcion.cpp
  src/mision.cpp
  src/evaluacion.cpp)
target_include_directories(rescue_vision PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
find_library(GEOGRAPHIC_LIB NAMES Geographic REQUIRED)
target_link_libraries(rescue_vision PUBLIC ${OpenCV_LIBS} ${GEOGRAPHIC_LIB})
target_include_directories(rescue_vision SYSTEM PUBLIC ${OpenCV_INCLUDE_DIRS})

add_executable(evaluar_segmentacion src/evaluar_segmentacion.cpp)
target_link_libraries(evaluar_segmentacion rescue_vision)

add_executable(evaluar_caras src/evaluar_caras.cpp)
target_link_libraries(evaluar_caras rescue_vision)

add_executable(segmentacion_node src/segmentacion_node.cpp)
target_link_libraries(segmentacion_node rescue_vision)
ament_target_dependencies(segmentacion_node rclcpp sensor_msgs geometry_msgs cv_bridge)

add_executable(mision_node src/mision_node.cpp)
target_link_libraries(mision_node rescue_vision)
ament_target_dependencies(mision_node rclcpp sensor_msgs geometry_msgs cv_bridge std_srvs as2_core as2_msgs
  as2_motion_reference_handlers)

install(TARGETS rescue_vision evaluar_segmentacion evaluar_caras segmentacion_node mision_node
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY include/ DESTINATION include)
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME} OPTIONAL)

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  # Carpeta datos/ del proyecto (capturas y texturas). tools/compilar.sh la copia al contenedor.
  set(RESCUE_DATOS "${CMAKE_CURRENT_SOURCE_DIR}/../../../datos" CACHE PATH "Carpeta datos/ del proyecto")
  ament_add_gtest(test_segmentacion test/test_segmentacion.cpp)
  target_link_libraries(test_segmentacion rescue_vision)
  target_compile_definitions(test_segmentacion PRIVATE RESCUE_DATOS="${RESCUE_DATOS}")
  ament_add_gtest(test_mision test/test_mision.cpp)
  target_link_libraries(test_mision rescue_vision)
endif()

ament_package()
