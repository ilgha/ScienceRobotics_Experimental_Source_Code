#include "poca_controller.h"
#include <argos3/core/utility/logging/argos_log.h> // LOG
#include <cstdlib>  // for strtol
#include <cmath>

/****************************************/
/************ CONSTRUCTOR ***************/
/****************************************/
CEPuckPoca::CEPuckPoca() :
   m_pcWheels(NULL),
   m_pcRangeBearingActuator(NULL),
   m_pcProximity(NULL),
   m_pcGround(NULL),
   m_pcLight(NULL),
   m_pcRangeBearing(NULL),
   m_pcPocaNet(NULL),
   m_bUseContinuous(false),
   m_strNetPath(""),
   m_fLeftSpeed(0.f),
   m_fRightSpeed(0.f),
   m_fMaxWheelVel(12.f),
   m_pcRefModel(NULL),
   m_pcBehavStop(NULL),
   m_pcBehavExploration(NULL),
   m_pcBehavPhototaxis(NULL),
   m_pcBehavAntiPhototaxis(NULL),
   m_pcBehavAttraction(NULL),
   m_pcBehavRepulsion(NULL),
   m_nSelectedAction(0),
   m_nHeuristic(-1),
   m_nDecisionPeriod(5),
   m_nStepCounter(0)
{
   // No further constructor code
}

/****************************************/
/**************** INIT ******************/
/****************************************/
void CEPuckPoca::Init(argos::TConfigurationNode& t_node) {

   /********** 1) Actuators **********/
   m_pcWheels = GetActuator<argos::CCI_EPuckWheelsActuator>("epuck_wheels");
   m_pcRangeBearingActuator = GetActuator<argos::CCI_EPuckRangeAndBearingActuator>("epuck_range_and_bearing");

   /********** 2) Sensors **********/
   m_pcProximity    = GetSensor<argos::CCI_EPuckProximitySensor>("epuck_proximity");
   m_pcGround       = GetSensor<argos::CCI_EPuckGroundSensor>("epuck_ground");
   m_pcLight        = GetSensor<argos::CCI_EPuckLightSensor>("epuck_light");
   m_pcRangeBearing = GetSensor<argos::CCI_EPuckRangeAndBearingSensor>("epuck_range_and_bearing");

   /********** 3) ReferenceModel + ID **********/
   m_pcRefModel = new ReferenceModel1Dot2();
   m_unRobotID = atoi(GetId().substr(5, 6).c_str());
   m_pcRefModel->SetRobotIdentifier(m_unRobotID);

   /********** 4) AutoMoDe behaviors **********/
   m_pcBehavStop          = new AutoMoDeBehaviourStop();
   m_pcBehavExploration   = new AutoMoDeBehaviourExploration();
   m_pcBehavPhototaxis    = new AutoMoDeBehaviourPhototaxis();
   m_pcBehavAntiPhototaxis= new AutoMoDeBehaviourAntiPhototaxis();
   m_pcBehavAttraction    = new AutoMoDeBehaviourAttraction();
   m_pcBehavRepulsion     = new AutoMoDeBehaviourRepulsion();

   m_vecBehaviors.push_back(m_pcBehavStop);         // index 0
   m_vecBehaviors.push_back(m_pcBehavExploration);  // index 1
   m_vecBehaviors.push_back(m_pcBehavAttraction);   // index 2
   m_vecBehaviors.push_back(m_pcBehavRepulsion);    // index 3
   m_vecBehaviors.push_back(m_pcBehavPhototaxis);   // index 4
   m_vecBehaviors.push_back(m_pcBehavAntiPhototaxis);// index 5

   // Example param passing
   m_pcBehavExploration->AddParameter("rwm", 5);
   m_pcBehavAttraction->AddParameter("att", 10000);
   m_pcBehavRepulsion->AddParameter("rep", 5);

   // Link each to the same robotDAO
   for(size_t i = 0; i < m_vecBehaviors.size(); ++i) {
       m_vecBehaviors[i]->SetRobotDAO(m_pcRefModel);
       m_vecBehaviors[i]->Init();
   }

   /********** 5) POCANetwork **********/
   m_pcPocaNet = new POCANetwork();

   // (a) read "net_path" from XML
   GetNodeAttributeOrDefault<std::string>(t_node, "net_path", m_strNetPath, m_strNetPath);
   // (b) load
   m_pcPocaNet->LoadWeights(m_strNetPath);

   // (c) check if it's continuous
   m_bUseContinuous = m_pcPocaNet->IsContinuous();

   // optional: read "heuristic" from XML
   GetNodeAttributeOrDefault(t_node, "heuristic", m_nHeuristic, m_nHeuristic);

   m_nStepCounter = 0;
   m_vPrevAction.clear();
}

/****************************************/
/**************** CONTROL STEP **********/
/****************************************/
void CEPuckPoca::ControlStep() {
   // 1) parse robot id from name
   unsigned char robotID = 0;
   const std::string& id = GetId();
   size_t pos = id.find_first_of("0123456789");
   if(pos != std::string::npos) {
      long val = std::strtol(id.substr(pos).c_str(), NULL, 10);
      robotID = static_cast<unsigned char>(val);
   }

   // 2) optionally send something via RAB
   argos::CCI_EPuckRangeAndBearingActuator::TData cMsg;
   cMsg[0] = robotID;
   cMsg[1] = static_cast<unsigned char>(id.size() % 256);
   cMsg[2] = 0;
   cMsg[3] = 0;
   if(m_pcRangeBearingActuator) {
       m_pcRangeBearingActuator->SetData(cMsg);
   }

   // 3) Build the 10‐dim observation
   m_vObservation = m_pcPocaNet->GetSensorData(m_pcProximity,
                                               m_pcLight,
                                               m_pcGround,
                                               m_pcRangeBearing);

   // ***** DEBUG: Print observation *****
   // LOG << "[Robot " << id << "] Observation = (";
   // for(size_t i = 0; i < m_vObservation.size(); ++i) {
   //    LOG << m_vObservation[i];
   //    if(i < m_vObservation.size() - 1) LOG << ", ";
   // }
   // LOG << ")" << std::endl;

   // 4) We define an action_mask of 6 unmasked actions
   std::vector<float> action_mask(6, 1.f);

   // 5) Forward pass => action
   bool bDeterministic = false;
   std::vector<float> newAction = m_pcPocaNet->Forward(m_vObservation, action_mask, bDeterministic);

   // Decision period logic: only change action every m_nDecisionPeriod steps
   if(m_nStepCounter % m_nDecisionPeriod == 0 || m_vPrevAction.empty()) {
      m_vAction = newAction; // update action
      m_vPrevAction = newAction;
   } else {
      m_vAction = m_vPrevAction; // reuse old action
   }
   m_nStepCounter++;

   // ***** DEBUG: Print action *****
   // LOG << "[Robot " << id << "] Action = (";
   // for(size_t i = 0; i < m_vAction.size(); ++i) {
   //    LOG << m_vAction[i];
   //    if(i < m_vAction.size() - 1) LOG << ", ";
   // }
   // LOG << ")" << std::endl;

   // 6) If continuous => interpret the 2D output as left/right
   if(m_bUseContinuous) {
      if(m_vAction.size() >= 2) {
         float aLeft  = m_vAction[0];
         float aRight = m_vAction[1];

         // clamp in [-1..1]
         if(aLeft  >  1.f) aLeft  =  1.f;
         if(aLeft  < -1.f) aLeft  = -1.f;
         if(aRight >  1.f) aRight =  1.f;
         if(aRight < -1.f) aRight = -1.f;

         m_fLeftSpeed  = aLeft  * m_fMaxWheelVel;
         m_fRightSpeed = aRight * m_fMaxWheelVel;
         if(m_pcWheels) {
            m_pcWheels->SetLinearVelocity(m_fLeftSpeed, m_fRightSpeed);
         }
      } else {
         // fallback => stop
         if(m_pcWheels) {
            m_pcWheels->SetLinearVelocity(0.f, 0.f);
         }
      }
   }
   else {
      // Discrete => the returned vector has size 1 => pick behavior
      int actIndex = 0;
      if(!m_vAction.empty()) {
         actIndex = static_cast<int>(m_vAction[0]);
         if(actIndex < 0) actIndex = 0;
         if(actIndex >= static_cast<int>(m_vecBehaviors.size())) actIndex = 0;
      }
      else {
         actIndex = 0; // fallback => stop
      }

      // Optional override via "heuristic" param
      if(m_nHeuristic >= 0) {
         m_nSelectedAction = m_nHeuristic;
      } else {
         m_nSelectedAction = actIndex;
      }

      // => update sensors in the reference model
      if(m_pcProximity) {
         const argos::CCI_EPuckProximitySensor::TReadings& proxReads = m_pcProximity->GetReadings();
         m_pcRefModel->SetProximityInput(proxReads);
      }
      if(m_pcLight) {
         const argos::CCI_EPuckLightSensor::TReadings& lightReads = m_pcLight->GetReadings();
         m_pcRefModel->SetLightInput(lightReads);
      }
      if(m_pcGround) {
         argos::CCI_EPuckGroundSensor::SReadings gr = m_pcGround->GetReadings();
         m_pcRefModel->SetGroundInput(gr);
      }
      if(m_pcRangeBearing) {
         const argos::CCI_EPuckRangeAndBearingSensor::TPackets& pkts = m_pcRangeBearing->GetPackets();
         m_pcRefModel->SetRangeAndBearingMessages(pkts);
      }

      // => call the selected behavior
      m_vecBehaviors[m_nSelectedAction]->ControlStep();

      // => get final speeds from the reference model
      float leftV  = m_pcRefModel->GetLeftWheelVelocity();//  * (16.f/12.f);
      float rightV = m_pcRefModel->GetRightWheelVelocity();// * (16.f/12.f);

      if(m_pcWheels) {
         m_pcWheels->SetLinearVelocity(leftV, rightV);
      }
   }

   // optionally clear RAB after read
   if(m_pcRangeBearing) {
      m_pcRangeBearing->ClearPackets();
   }
}

/****************************************/
/**************** RESET *****************/
/****************************************/
void CEPuckPoca::Reset() {
   // reset reference model
   if(m_pcRefModel) {
      m_pcRefModel->Reset();
   }
   // reset each behavior
   for(size_t i=0; i<m_vecBehaviors.size(); ++i) {
      if(m_vecBehaviors[i]) {
         m_vecBehaviors[i]->Reset();
      }
   }

   m_nStepCounter = 0;
   m_vPrevAction.clear();
   if(m_pcPocaNet) m_pcPocaNet->ResetCyclamenLSTM();
}

/****************************************/
/**************** DESTROY ***************/
/****************************************/
void CEPuckPoca::Destroy() {
   if(m_pcRefModel) {
      delete m_pcRefModel;
      m_pcRefModel = NULL;
   }
   // free behaviors
   for(size_t i=0; i<m_vecBehaviors.size(); ++i) {
      if(m_vecBehaviors[i]) {
         delete m_vecBehaviors[i];
         m_vecBehaviors[i] = NULL;
      }
   }
   m_vecBehaviors.clear();

   // free POCANetwork
   if(m_pcPocaNet) {
      delete m_pcPocaNet;
      m_pcPocaNet = NULL;
   }
}

REGISTER_CONTROLLER(CEPuckPoca, "poca_controller");
