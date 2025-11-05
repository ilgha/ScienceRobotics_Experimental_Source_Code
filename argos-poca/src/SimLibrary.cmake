include_directories(/usr/include/eigen3)
include_directories(${CMAKE_SOURCE_DIR} ${ARGOS_INCLUDE_DIRS})
link_directories(${ARGOS_LIBRARY_DIRS})

add_library(poca_controller SHARED 
    poca_controller.cpp
    poca_controller.h
    poca_network.cpp
    poca_network.h
    # Behaviours headers
    modules/AutoMoDeBehaviour.h
    modules/AutoMoDeBehaviourAntiPhototaxis.h
    modules/AutoMoDeBehaviourPhototaxis.h
    modules/AutoMoDeBehaviourAttraction.h
    modules/AutoMoDeBehaviourRepulsion.h
    modules/AutoMoDeBehaviourStop.h
    modules/AutoMoDeBehaviourExploration.h
    # Behaviours source
    modules/AutoMoDeBehaviour.cpp
    modules/AutoMoDeBehaviourAntiPhototaxis.cpp
    modules/AutoMoDeBehaviourPhototaxis.cpp
    modules/AutoMoDeBehaviourAttraction.cpp
    modules/AutoMoDeBehaviourRepulsion.cpp
    modules/AutoMoDeBehaviourStop.cpp
    modules/AutoMoDeBehaviourExploration.cpp
    )

target_link_libraries(poca_controller
  argos3core_${ARGOS_BUILD_FOR}
  argos3plugin_${ARGOS_BUILD_FOR}_epuck
  argos3plugin_${ARGOS_BUILD_FOR}_genericrobot
  )

install(
  FILES ${HEADERS}
  DESTINATION include/argos3/demiurge/epuck-poca)

# Install location for the e-puck plugin
install(TARGETS poca_controller
  LIBRARY DESTINATION lib/argos3
  ARCHIVE DESTINATION lib/argos3)
