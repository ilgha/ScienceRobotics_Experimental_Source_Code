# Set up ARGoS compilation information
include_directories(${CMAKE_SOURCE_DIR} ${ARGOS_INCLUDE_DIRS})
link_directories(${ARGOS_LIBRARY_DIRS})

# Headers
set(POCA_HEADERS
    poca_controller.h
    poca_network.h
	# Behaviours
	modules/AutoMoDeBehaviour.h
	modules/AutoMoDeBehaviourAntiPhototaxis.h
	modules/AutoMoDeBehaviourPhototaxis.h
	modules/AutoMoDeBehaviourAttraction.h
	modules/AutoMoDeBehaviourRepulsion.h
	modules/AutoMoDeBehaviourStop.h
	modules/AutoMoDeBehaviourExploration.h)

# Sources
set(POCA_SOURCES
    poca_controller.cpp
    poca_network.cpp
	# Behaviours
	modules/AutoMoDeBehaviour.cpp
	modules/AutoMoDeBehaviourAntiPhototaxis.cpp
	modules/AutoMoDeBehaviourPhototaxis.cpp
	modules/AutoMoDeBehaviourAttraction.cpp
	modules/AutoMoDeBehaviourRepulsion.cpp
	modules/AutoMoDeBehaviourStop.cpp
	modules/AutoMoDeBehaviourExploration.cpp)

add_executable(poca /home/trackingsystem/Ilyes/tycho_engine/src/plugins/robots/e-puck/real_robot/real_epuck_its.h /home/trackingsystem/Ilyes/tycho_engine/src/plugins/robots/e-puck/real_robot/real_epuck_its_main.cpp ${POCA_HEADERS} ${POCA_SOURCES})
target_link_libraries(poca argos3plugin_${ARGOS_BUILD_FOR}_epuck argos3_demiurge_epuck_dao argos3plugin_${ARGOS_BUILD_FOR}_genericvirtualsensorsandactuators)



# # toolchain.cmake
# set(CMAKE_SYSTEM_NAME Linux)

# # Specify the compiler
# set(CMAKE_C_COMPILER /usr/bin/gcc-9)
# set(CMAKE_CXX_COMPILER /usr/bin/g++-9)

# # Specify the correct libstdc++ library path
# set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wl,-rpath,/usr/lib/gcc/x86_64-linux-gnu/9")

# add_library(epuck_daisy_controller SHARED 
#     EpuckNNController.h
#     EpuckDaisyController.cpp
#     EpuckDaisyController.h
#     # Behaviours headers
#     modules/AutoMoDeBehaviour.h
#     modules/AutoMoDeBehaviourAntiPhototaxis.h
#     modules/AutoMoDeBehaviourPhototaxis.h
#     modules/AutoMoDeBehaviourAttraction.h
#     modules/AutoMoDeBehaviourRepulsion.h
#     modules/AutoMoDeBehaviourStop.h
#     modules/AutoMoDeBehaviourExploration.h
#     # Behaviours source
#     modules/AutoMoDeBehaviour.cpp
#     modules/AutoMoDeBehaviourAntiPhototaxis.cpp
#     modules/AutoMoDeBehaviourPhototaxis.cpp
#     modules/AutoMoDeBehaviourAttraction.cpp
#     modules/AutoMoDeBehaviourRepulsion.cpp
#     modules/AutoMoDeBehaviourStop.cpp
#     modules/AutoMoDeBehaviourExploration.cpp
#     )

# # Set C++17 standard for the additional target
# set_property(TARGET epuck_daisy_controller PROPERTY CXX_STANDARD 17)
# set_property(TARGET epuck_daisy_controller PROPERTY CXX_STANDARD_REQUIRED ON)
# set_property(TARGET epuck_daisy_controller PROPERTY CXX_EXTENSIONS OFF)

# target_link_libraries(epuck_daisy_controller
#   argos3core_${ARGOS_BUILD_FOR}
#   argos3plugin_${ARGOS_BUILD_FOR}_epuck
#   argos3plugin_${ARGOS_BUILD_FOR}_genericrobot
#   )
 
# ### Compiling Daisy for the real epucks
# # Set up ARGoS compilation information
# include_directories(${CMAKE_SOURCE_DIR} ${ARGOS_INCLUDE_DIRS})
# link_directories(${ARGOS_LIBRARY_DIRS})
 
# # Headers
# set(SWARMAC_HEADERS
#         EpuckNNController.h
#         EpuckDaisyController.h
#         # Behaviours
#         modules/AutoMoDeBehaviour.h
#         modules/AutoMoDeBehaviourAntiPhototaxis.h
#         modules/AutoMoDeBehaviourPhototaxis.h
#         modules/AutoMoDeBehaviourAttraction.h
#         modules/AutoMoDeBehaviourRepulsion.h
#         modules/AutoMoDeBehaviourStop.h
#         modules/AutoMoDeBehaviourExploration.h)
 
# # Sources
# set(SWARMAC_SOURCES
#         EpuckDaisyController.cpp
#         # Behaviours
#         modules/AutoMoDeBehaviour.cpp
#         modules/AutoMoDeBehaviourAntiPhototaxis.cpp
#         modules/AutoMoDeBehaviourPhototaxis.cpp
#         modules/AutoMoDeBehaviourAttraction.cpp
#         modules/AutoMoDeBehaviourRepulsion.cpp
#         modules/AutoMoDeBehaviourStop.cpp
#         modules/AutoMoDeBehaviourExploration.cpp)
 
# add_executable(epuck_daisy_controller /home/ilyes/argos3-tycho/src/plugins/robots/e-puck/real_robot/real_epuck_its.h /home/ilyes/argos3-tycho/src/plugins/robots/e-puck/real_robot/real_epuck_its_main.cpp ${SWARMAC_HEADERS} ${SWARMAC_SOURCES})
# target_link_libraries(epuck_daisy_controller argos3plugin_${ARGOS_BUILD_FOR}_epuck argos3_demiurge_epuck_dao argos3plugin_${ARGOS_BUILD_FOR}_genericvirtualsensorsandactuators)
 