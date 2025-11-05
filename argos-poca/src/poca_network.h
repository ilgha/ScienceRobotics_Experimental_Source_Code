#ifndef POCA_NETWORK_H
#define POCA_NETWORK_H

#include <string>
#include <vector>
#include <argos3/plugins/robots/e-puck/control_interface/ci_epuck_proximity_sensor.h>
#include <argos3/plugins/robots/e-puck/control_interface/ci_epuck_light_sensor.h>
#include <argos3/plugins/robots/e-puck/control_interface/ci_epuck_ground_sensor.h>
#include <argos3/plugins/robots/e-puck/control_interface/ci_epuck_range_and_bearing_sensor.h>


/**
 * Four types of networks, matching "Dandelion", "Daisy", "Lilly", "Tulip".
 * - Dandelion => 24 inputs => continuous outputs (2 values)
 * - Daisy     => 24 inputs => discrete outputs (6 actions)
 *               Two hidden layers with 512 neurons each.
 * - Lilly     =>  4 inputs => discrete outputs (6 actions)
 *               Two hidden layers with 512 neurons each.
 * - Tulip     =>  4 inputs => discrete outputs (6 actions)
 *               One hidden layer with 128 neurons.
 * - Cyclamen  =>  4 inputs => discrete outputs (6 actions)
 *               One hidden layer with 128 neurons, one LSTM with 128 hidden neurons.
 */
enum ControllerType {
    DANDELION = 0,
    DAISY     = 1,
    LILLY     = 2,
    TULIP     = 3,
    CYCLAMEN  = 4
};


/**
 * POCANetwork: Loads weights from a .txt file (exported by onnx2txt),
 * and provides GetSensorData() + Forward().
 *
 * For Daisy/Dandelion, m_fc1_weight and m_fc2_weight are used.
 * For Lilly, m_fc1_weight and m_fc2_weight (size 512 x 4) is used;
 * For Tulip, only m_fc1_weight (size 128 x 4) is used; m_fc2_weight is ignored.
 */
class POCANetwork {
public:
   POCANetwork();
   ~POCANetwork() {}

   void LoadWeights(const std::string& filename);

   /**
    * Build the observation vector from ARGoS sensors.
    * For Dandelion/Daisy: returns 24 floats; for Lilly/Tulip: 4 floats.
    */
   std::vector<float> GetSensorData(argos::CCI_EPuckProximitySensor*       pcProx,
                                    argos::CCI_EPuckLightSensor*           pcLight,
                                    argos::CCI_EPuckGroundSensor*          pcGround,
                                    argos::CCI_EPuckRangeAndBearingSensor* pcRAB);

   /**
    * Forward pass:
    * - Dandelion: continuous => returns 2 floats (e.g. wheel speeds).
    * - Daisy: discrete => returns 1 float = selected action index [0..5] using 2 hidden layers (512 neurons each).
    * - Lilly: discrete => returns 1 float = selected action index [0..5] using 2 hidden layers (512 neurons each).
    * - Tulip: discrete => returns 1 float = selected action index [0..5] using 1 hidden layer (128 neurons).
    */
   std::vector<float> Forward(const std::vector<float>& vecObs,
                              const std::vector<float>& vecActionMask,
                              bool bDeterministic);

   bool IsContinuous() const { return (m_eType == DANDELION); }

   void SetType(ControllerType eType) { m_eType = eType; }
   ControllerType GetType() const { return m_eType; }

   // Reset LSTM state for Cyclamen
   void ResetCyclamenLSTM();

private:
   ControllerType m_eType; ///< Which net type?

   // For Dandelion: 2-layer MLP with 256 hidden units (continuous)
   // For Daisy: 2-layer MLP with 512 hidden units (discrete)
   // For Lilly: 2-layer MLP with 512 hidden units (discrete)
   // For Tulip: only the first layer is used, with 128 hidden units (discrete).
   std::vector<std::vector<float> > m_fc1_weight;
   std::vector<float>              m_fc1_bias;

   std::vector<std::vector<float> > m_fc2_weight;
   std::vector<float>              m_fc2_bias;

   // For Dandelion (continuous branch)
   std::vector<std::vector<float> > m_mu_weight;
   std::vector<float>              m_mu_bias;

   std::vector<std::vector<float> > m_log_std_weight;
   std::vector<float>              m_log_std_bias;

   // For Daisy and Lilly (discrete branch)
   std::vector<std::vector<float> > m_policy_weight;
   std::vector<float>              m_policy_bias;

   std::vector<float> m_log_sigma; // (optional)

   // Cyclamen
   std::vector<std::vector<float> > m_cyclamen_fc1_weight; // [128][4]
   std::vector<float>               m_cyclamen_fc1_bias;   // [128]
   std::vector<std::vector<float> > m_cyclamen_w_ih;       // [512][128]
   std::vector<std::vector<float> > m_cyclamen_w_hh;       // [512][128]
   std::vector<float>               m_cyclamen_b_ih;       // [512]
   std::vector<float>               m_cyclamen_b_hh;       // [512]
   std::vector<std::vector<float> > m_cyclamen_out_w;      // [6][128]
   std::vector<float>               m_cyclamen_out_b;      // [6]
   std::vector<float>               m_cyclamen_hidden;     // [128]
   std::vector<float>               m_cyclamen_cell;       // [128]

   // Random seed for sampling
   unsigned int m_uSeed;

   // Helpers
   int   RandomInt(int range);
   float RandomFloat(float range);
   float SampleNormal();

   float Sigmoid(float x);
   float Swish(float x);
   std::vector<float> Softmax(const std::vector<float>& in);

   float ClassifyGround(float val) {
      if(val < 0.05f)      return 0.f;   // black
      else if(val > 0.95)  return 1.f;   // white
      else                return 0.5f;  // grey
   }
};

#endif // POCA_NETWORK_H
