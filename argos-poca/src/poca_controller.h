#ifndef POCA_CONTROLLER_H
#define POCA_CONTROLLER_H

#include <argos3/core/control_interface/ci_controller.h>
#include <argos3/core/utility/logging/argos_log.h>
#include <argos3/core/utility/configuration/argos_configuration.h>

// e-puck sensors/actuators
#include <argos3/plugins/robots/e-puck/control_interface/ci_epuck_wheels_actuator.h>
#include <argos3/plugins/robots/e-puck/control_interface/ci_epuck_range_and_bearing_actuator.h>
#include <argos3/plugins/robots/e-puck/control_interface/ci_epuck_proximity_sensor.h>
#include <argos3/plugins/robots/e-puck/control_interface/ci_epuck_light_sensor.h>
#include <argos3/plugins/robots/e-puck/control_interface/ci_epuck_ground_sensor.h>
#include <argos3/plugins/robots/e-puck/control_interface/ci_epuck_range_and_bearing_sensor.h>

// Demiurge epuck-dao
#include <argos3/demiurge/epuck-dao/ReferenceModel1Dot2.h>

// AutoMoDe behaviors
#include "modules/AutoMoDeBehaviour.h"
#include "modules/AutoMoDeBehaviourStop.h"
#include "modules/AutoMoDeBehaviourRepulsion.h"
#include "modules/AutoMoDeBehaviourPhototaxis.h"
#include "modules/AutoMoDeBehaviourAttraction.h"
#include "modules/AutoMoDeBehaviourAntiPhototaxis.h"
#include "modules/AutoMoDeBehaviourExploration.h"

/* Our custom network class */
#include "poca_network.h"

class CEPuckPoca : public argos::CCI_Controller {
public:
   CEPuckPoca();
   virtual ~CEPuckPoca() {}

   virtual void Init(argos::TConfigurationNode& t_node);
   virtual void ControlStep();
   virtual void Reset();
   virtual void Destroy();

private:
   // Actuators
   argos::CCI_EPuckWheelsActuator*          m_pcWheels;
   argos::CCI_EPuckRangeAndBearingActuator* m_pcRangeBearingActuator;

   // Sensors
   argos::CCI_EPuckProximitySensor*         m_pcProximity;
   argos::CCI_EPuckGroundSensor*            m_pcGround;
   argos::CCI_EPuckLightSensor*             m_pcLight;
   argos::CCI_EPuckRangeAndBearingSensor*   m_pcRangeBearing;

   // The older-C++ POCANetwork
   POCANetwork*        m_pcPocaNet;
   bool                m_bUseContinuous;
   std::vector<float>  m_vObservation;
   std::vector<float>  m_vAction;
   std::string         m_strNetPath;

   // final wheel speeds
   float m_fLeftSpeed;
   float m_fRightSpeed;
   float m_fMaxWheelVel;

   // Demiurge ref model + behaviors
   ReferenceModel1Dot2*       m_pcRefModel;
   argos::AutoMoDeBehaviour*  m_pcBehavStop;
   argos::AutoMoDeBehaviour*  m_pcBehavExploration;
   argos::AutoMoDeBehaviour*  m_pcBehavPhototaxis;
   argos::AutoMoDeBehaviour*  m_pcBehavAntiPhototaxis;
   argos::AutoMoDeBehaviour*  m_pcBehavAttraction;
   argos::AutoMoDeBehaviour*  m_pcBehavRepulsion;
   std::vector<argos::AutoMoDeBehaviour*> m_vecBehaviors;

   int m_nSelectedAction;
   int m_nHeuristic;
   int m_unRobotID;

   int m_nDecisionPeriod;
   int m_nStepCounter;
   std::vector<float> m_vPrevAction;
};

#endif // POCA_CONTROLLER_H
