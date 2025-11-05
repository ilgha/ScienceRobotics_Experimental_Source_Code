#include "poca_network.h"

#include <argos3/core/utility/logging/argos_log.h> // LOG

#include <cstdio>    // fopen, fscanf, fclose
#include <cstdlib>   // srand, rand
#include <cmath>     // exp, log, sqrt, cos, sin
#include <iostream>  // std::cerr
#include <algorithm> // std::max

/****************************************/
/******** CONSTRUCTOR ********************/
/****************************************/
POCANetwork::POCANetwork()
 : m_eType(DANDELION),
   m_uSeed(12345U)
{
   std::srand(m_uSeed);

   // Cyclamen init (LSTM)
   m_cyclamen_fc1_weight.resize(128, std::vector<float>(4,   0.f));
   m_cyclamen_fc1_bias.  resize(128,                    0.f);
   // LSTM: 4× gates × hidden_size=64  → 256 rows
   m_cyclamen_w_ih.      resize(256, std::vector<float>(128, 0.f));
   m_cyclamen_w_hh.      resize(256, std::vector<float>(64,  0.f));
   m_cyclamen_b_ih.      resize(256,                    0.f);
   m_cyclamen_b_hh.      resize(256,                    0.f);
   // Output head from hidden_size=64 → 6
   m_cyclamen_out_w.     resize(6,   std::vector<float>(64,  0.f));
   m_cyclamen_out_b.     resize(6,                       0.f);
   // Internal LSTM state size = hidden_size = 64
   m_cyclamen_hidden.    resize(64,                      0.f);
   m_cyclamen_cell.      resize(64,                      0.f);
}

/****************************************/
/******** RANDOM HELPERS ****************/
/****************************************/
int POCANetwork::RandomInt(int range) {
   if(range <= 0) return 0;
   return std::rand() % range;
}

float POCANetwork::RandomFloat(float range) {
   float r = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
   return r * range;
}

float POCANetwork::SampleNormal() {
   float u1 = 1.f - static_cast<float>(std::rand()) / RAND_MAX;
   float u2 = 1.f - static_cast<float>(std::rand()) / RAND_MAX;
   float r  = std::sqrt(-2.f * std::log(u1));
   float th = 2.f * 3.14159265359f * u2;
   return r * std::cos(th);
}

/****************************************/
/******** ACTIVATIONS ********************/
/****************************************/
float POCANetwork::Sigmoid(float x) {
   if(x > 15.f)  return 1.f;
   if(x < -15.f) return 0.f;
   return 1.f / (1.f + std::exp(-x));
}

float POCANetwork::Swish(float x) {
   float s = Sigmoid(x);
   return x * s;
}

std::vector<float> POCANetwork::Softmax(const std::vector<float>& invec) {
   std::vector<float> out(invec.size(), 0.f);
   if(invec.empty()) return out;
   float maxVal = invec[0];
   for(size_t i = 1; i < invec.size(); ++i) {
      if(invec[i] > maxVal)
         maxVal = invec[i];
   }
   float sumExp = 0.f;
   for(size_t i = 0; i < invec.size(); ++i) {
      float val = std::exp(invec[i] - maxVal);
      out[i] = val;
      sumExp += val;
   }
   if(sumExp < 1e-9f) sumExp = 1e-9f;
   for(size_t i = 0; i < invec.size(); ++i) {
      out[i] /= sumExp;
   }
   return out;
}

void POCANetwork::ResetCyclamenLSTM() {
   std::fill(m_cyclamen_hidden.begin(), m_cyclamen_hidden.end(), 0.0f);
   std::fill(m_cyclamen_cell.begin(), m_cyclamen_cell.end(), 0.0f);
}

/****************************************/
/******** LOAD WEIGHTS ******************/
/****************************************/
void POCANetwork::LoadWeights(const std::string& filename) {
   FILE* fp = std::fopen(filename.c_str(), "r");
   if(!fp) {
      std::cerr << "[POCANetwork::LoadWeights] Cannot open " << filename << std::endl;
      return;
   }

   // Read net type
   char netTypeBuf[64];
   if(std::fscanf(fp, "%63s", netTypeBuf) == 1) {
      std::string s(netTypeBuf);
      if(s == "DANDELION")      m_eType = DANDELION;
      else if(s == "DAISY")     m_eType = DAISY;
      else if(s == "LILLY")     m_eType = LILLY;
      else if(s == "TULIP")     m_eType = TULIP;
      else if(s == "CYCLAMEN")  m_eType = CYCLAMEN;
      else {
         std::cerr << "[LoadWeights] Unknown net type: " << s << std::endl;
         std::fclose(fp);
         return;
      }
   } else {
      std::cerr << "[LoadWeights] Could not read net type line." << std::endl;
      std::fclose(fp);
      return;
   }

   // Read layer weights
   char nameBuf[128];
   while(!std::feof(fp)) {
      if(std::fscanf(fp, "%127s", nameBuf) != 1) break;
      int ndims;
      if(std::fscanf(fp, "%d", &ndims) != 1) break;
      std::string sName(nameBuf);

      if(ndims == 2) {
         int rows, cols;
         if(std::fscanf(fp, "%d %d", &rows, &cols) != 2) break;
         std::vector<std::vector<float> > mat(rows, std::vector<float>(cols, 0.f));
         for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
               float val;
               if(std::fscanf(fp, "%f", &val) != 1) {
                  std::cerr << "[LoadWeights] Error reading matrix data" << std::endl;
                  std::fclose(fp);
                  return;
               }
               mat[r][c] = val;
            }
         }

         // CYCLAMEN (handle ONNX/ML-Agents names)
         if(m_eType == CYCLAMEN) {
            // fc1.weight   (128×4)
            if(sName.find("fc1.weight") != std::string::npos ||
               sName.find("seq_layers.0.weight") != std::string::npos)
            {
               for(int i = 0; i < 128 && i < (int)mat.size(); ++i)
                  for(int j = 0; j <  4 && j < (int)mat[i].size(); ++j)
                     m_cyclamen_fc1_weight[i][j] = mat[i][j];
            }
            // lstm.weight_ih_l0  (256×128)
            else if(sName.find("lstm.weight_ih_l0") != std::string::npos ||
                  sName.find("LSTM_93")          != std::string::npos)
            {
               for(int i = 0; i < 256 && i < (int)mat.size(); ++i)
                  for(int j = 0; j < 128 && j < (int)mat[i].size(); ++j)
                     m_cyclamen_w_ih[i][j] = mat[i][j];
            }
            // lstm.weight_hh_l0  (256×64)
            else if(sName.find("lstm.weight_hh_l0") != std::string::npos ||
                  sName.find("LSTM_94")          != std::string::npos)
            {
               for(int i = 0; i < 256 && i < (int)mat.size(); ++i)
                  for(int j = 0; j <  64 && j < (int)mat[i].size(); ++j)
                     m_cyclamen_w_hh[i][j] = mat[i][j];
            }
            // out.weight   (6×64)
            else if(sName.find("out.weight") != std::string::npos ||
                  sName.find("branches.0.weight") != std::string::npos)
            {
               for(int i = 0; i < 6   && i < (int)mat.size(); ++i)
                  for(int j = 0; j < 64 && j < (int)mat[i].size(); ++j)
                     m_cyclamen_out_w[i][j] = mat[i][j];
            }
         }
         else if(sName.find("seq_layers.0.weight") != std::string::npos) {
            m_fc1_weight = mat;
         }
         else if(sName.find("seq_layers.2.weight") != std::string::npos) {
            m_fc2_weight = mat;
         }
         else if(m_eType == DANDELION && sName.find("mu.weight") != std::string::npos) {
            m_mu_weight = mat;
         }
         else if(m_eType != DANDELION && sName.find("branches.0.weight") != std::string::npos) {
            m_policy_weight = mat;
         }
         else if(m_eType == DANDELION && sName.find("log_std.weight") != std::string::npos) {
            m_log_std_weight = mat;
         }
         else if(m_eType == DANDELION && sName.find("log_sigma") != std::string::npos) {
            if(rows == 1 && cols == 2) {
               m_log_std_weight.resize(2);
               for (int a = 0; a < 2; a++) {
                  m_log_std_weight[a].resize(512, mat[0][a]);
               }
            } else {
               std::cerr << "[LoadWeights] Unexpected shape for log_sigma" << std::endl;
            }
         }
      }
      else if(ndims == 1) {
         int rows;
         if(std::fscanf(fp, "%d", &rows) != 1) break;
         std::vector<float> vec(rows, 0.f);
         for (int r = 0; r < rows; ++r) {
            float val;
            if(std::fscanf(fp, "%f", &val) != 1) {
               std::cerr << "[LoadWeights] Error reading vector data" << std::endl;
               std::fclose(fp);
               return;
            }
            vec[r] = val;
         }
         // CYCLAMEN (handle ONNX/ML-Agents names)
         if(m_eType == CYCLAMEN) {
            // fc1.bias  (128)
            if(sName.find("fc1.bias") != std::string::npos ||
               sName.find("seq_layers.0.bias") != std::string::npos)
            {
               for(int i = 0; i < 128 && i < (int)vec.size(); ++i)
                  m_cyclamen_fc1_bias[i] = vec[i];
            }
            // lstm.bias_ih_l0  (256)
            else if(sName.find("lstm.bias_ih_l0") != std::string::npos && vec.size() == 256)
            {
               for(int i = 0; i < 256; ++i)
                  m_cyclamen_b_ih[i] = vec[i];
            }
            // lstm.bias_hh_l0  (256)
            else if(sName.find("lstm.bias_hh_l0") != std::string::npos && vec.size() == 256)
            {
               for(int i = 0; i < 256; ++i)
                  m_cyclamen_b_hh[i] = vec[i];
            }
            // out.bias  (6)
            else if(sName.find("out.bias") != std::string::npos ||
                  sName.find("branches.0.bias") != std::string::npos)
            {
               for(int i = 0; i < 6 && i < (int)vec.size(); ++i)
                  m_cyclamen_out_b[i] = vec[i];
            }
         }
         else if(sName.find("seq_layers.0.bias") != std::string::npos) {
            m_fc1_bias = vec;
         }
         else if(sName.find("seq_layers.2.bias") != std::string::npos) {
            m_fc2_bias = vec;
         }
         else if(m_eType == DANDELION && sName.find("mu.bias") != std::string::npos) {
            m_mu_bias = vec;
         }
         else if(m_eType != DANDELION && sName.find("branches.0.bias") != std::string::npos) {
            m_policy_bias = vec;
         }
         else if(m_eType == DANDELION && sName.find("log_std.bias") != std::string::npos) {
            m_log_std_bias = vec;
         }
         else if(m_eType == DANDELION && sName.find("log_sigma") != std::string::npos) {
            m_log_sigma = vec;
         }
      }
      else {
         // Unknown dimension; skip.
         break;
      }
   }

   // If we are DANDELION and no log_std.bias was loaded, initialize it with zeros.
   if(m_eType == DANDELION && m_log_std_bias.size() < 2) {
      m_log_std_bias.resize(2, 0.f);
   }
   std::fclose(fp);
}


/****************************************/
/******** GET SENSOR DATA ***************/
/****************************************/
std::vector<float> POCANetwork::GetSensorData(argos::CCI_EPuckProximitySensor* pcProx,
                                              argos::CCI_EPuckLightSensor*     pcLight,
                                              argos::CCI_EPuckGroundSensor*    pcGround,
                                              argos::CCI_EPuckRangeAndBearingSensor* pcRAB)
{
   // For DANDELION or DAISY: 24 inputs; for LILLY: 4 inputs.
   if(m_eType == DANDELION || m_eType == DAISY) {
      std::vector<float> obs(24, 0.f);
      int idx = 0;

      // (1) 8 proximity
      if(pcProx) {
         const argos::CCI_EPuckProximitySensor::TReadings& proxReads = pcProx->GetReadings();
         for(size_t i = 0; i < proxReads.size() && i < 8; ++i) {
            obs[idx++] = proxReads[i].Value;
         }
      } else {
         idx += 8;
      }

      // (2) 8 light
      if(pcLight) {
         const argos::CCI_EPuckLightSensor::TReadings& li = pcLight->GetReadings();
         for(size_t i = 0; i < li.size() && i < 8; ++i) {
            obs[idx++] = li[i].Value;
         }
      } else {
         idx += 8;
      }

      // (3) ground: 3 floats in {0, 0.5, 1}
      if(pcGround) {
         argos::CCI_EPuckGroundSensor::SReadings g = pcGround->GetReadings();
         float l = ClassifyGround(g.Left);
         float c = ClassifyGround(g.Center);
         float r = ClassifyGround(g.Right);
         obs[idx++] = l;
         obs[idx++] = c;
         obs[idx++] = r;
      } else {
         obs[idx++] = 0.5f; obs[idx++] = 0.5f; obs[idx++] = 0.5f;
      }

      // (4) RAB: 5 floats: ztilde + 4 directional projections
      float zt = 0.f, wrbX = 0.f, wrbY = 0.f;
      if(pcRAB) {
         const argos::CCI_EPuckRangeAndBearingSensor::TPackets& pkts = pcRAB->GetPackets();
         int n = pkts.size();
         zt = 1.f - 2.f / (1.f + std::exp((float)n));
         for(size_t _i = 0; _i < pkts.size(); ++_i) {
            argos::CCI_EPuckRangeAndBearingSensor::SReceivedPacket* p = pkts[_i];
            float dist = p->Range;
            if(dist < 1e-5f) dist = 1e-5f;
            float b = p->Bearing.GetValue();
            float invd = 1.f / dist;
            wrbX += invd * std::cos(b);
            wrbY += invd * std::sin(b);
         }
      }
      obs[idx++] = zt;
      static float degs[4] = {45.f, 135.f, 225.f, 315.f};
      for (int iAng = 0; iAng < 4; iAng++) {
         float rad = degs[iAng] * 3.14159f / 180.f;
         float dx = std::cos(rad), dy = std::sin(rad);
         float proj = wrbX * dx + wrbY * dy;
         obs[idx++] = proj;
      }

      return obs;
   }
   else { // LILLY OR TULIP OR CYCLAMEN: 4 inputs => 3 ground + ztilde
      std::vector<float> obs(4, 0.f);
      if(pcGround) {
         argos::CCI_EPuckGroundSensor::SReadings g = pcGround->GetReadings();
         obs[0] = ClassifyGround(g.Left);
         obs[1] = ClassifyGround(g.Center);
         obs[2] = ClassifyGround(g.Right);
         // argos::LOG << "Ground Sensors = (";
         // argos::LOG << g.Left << ",";
         // argos::LOG << g.Center << ",";
         // argos::LOG << g.Right << ")\n";

      } else {
         obs[0] = 0.5f; obs[1] = 0.5f; obs[2] = 0.5f;
      }
      float zt = 0.f;
      if(pcRAB) {
         const argos::CCI_EPuckRangeAndBearingSensor::TPackets& pkts = pcRAB->GetPackets();
         int n = pkts.size();
         // argos::LOG << "pkt size = " << n << "\n";
         zt = 1.f - 2.f / (1.f + std::exp((float)n));
      }
      obs[3] = zt;
      return obs;
   }
}

/****************************************/
/******** FORWARD ************************/
/****************************************/
std::vector<float> POCANetwork::Forward(const std::vector<float>& obs,
                                        const std::vector<float>& action_mask,
                                        bool deterministic)
{
   // Continuous branch (Dandelion) remains unchanged.
   if(m_eType == DANDELION) {
      if(obs.size() != 24) {
         std::cerr << "[Forward:Dandelion] Expected 24-dim observation!\n";
         return std::vector<float>(2, 0.f);
      }
      // (Using hidden size = 512 for Dandelion, unchanged)
      std::vector<float> hidden1(512, 0.f);
      for(int i = 0; i < 512; i++) {
         float sum = m_fc1_bias[i];
         for(size_t j = 0; j < obs.size(); j++) {
            sum += m_fc1_weight[i][j] * obs[j];
         }
         float s = Sigmoid(sum);
         hidden1[i] = sum * s;
      }
      std::vector<float> hidden2(512, 0.f);
      for(int i = 0; i < 512; i++) {
         float sum = m_fc2_bias[i];
         for(int j = 0; j < 512; j++) {
            sum += m_fc2_weight[i][j] * hidden1[j];
         }
         float s = Sigmoid(sum);
         hidden2[i] = sum * s;
      }
      // Continuous branch: compute mu and log_std.
      if(m_mu_weight.empty() || m_mu_weight.size() < 2 ||
         m_mu_bias.size() < 2 ||
         m_log_std_weight.empty() || m_log_std_weight.size() < 2 ||
         m_log_std_bias.size() < 2) {
         std::cerr << "[Forward:Dandelion] mu/log_std not loaded.\n";
         return std::vector<float>(2, 0.f);
      }
      std::vector<float> mean(2, 0.f);
      for(int a = 0; a < 2; a++) {
         float sum = m_mu_bias[a];
         for(int i = 0; i < 512; i++) {
            sum += m_mu_weight[a][i] * hidden2[i];
         }
         mean[a] = sum;
      }
      std::vector<float> logstd(2, 0.f);
      for(int a = 0; a < 2; a++) {
         float sum = m_log_std_bias[a];
         for(int i = 0; i < 512; i++) {
            sum += m_log_std_weight[a][i] * hidden2[i];
         }
         if(sum > 3.f) sum = 3.f;
         if(sum < -3.f) sum = -3.f;
         logstd[a] = sum;
      }
      if(deterministic) {
         std::vector<float> action(2, 0.f);
         for(int a = 0; a < 2; a++) {
            float val = mean[a];
            if(val > 3.f) val = 3.f;
            if(val < -3.f) val = -3.f;
            action[a] = val / 3.f;
         }
         return action;
      } else {
         std::vector<float> action(2, 0.f);
         for(int a = 0; a < 2; a++) {
            float noise = SampleNormal();
            float stdv = std::exp(logstd[a]);
            float val = mean[a] + stdv * noise;
            if(val > 3.f) val = 3.f;
            if(val < -3.f) val = -3.f;
            action[a] = val / 3.f;
         }
         return action;
      }
   }
   else if(m_eType == CYCLAMEN) {
      if(obs.size() != 4) {
         std::cerr << "[Forward:Cyclamen] Expected 4-dim observation!" << std::endl;
         return std::vector<float>(1, 0.f);
      }
      // FC1: 4 → 128
      std::vector<float> fc1_out(128, 0.f);
      for(int i = 0; i < 128; ++i) {
         float sum = m_cyclamen_fc1_bias[i];
         for(int j = 0; j < 4; ++j) {
            sum += m_cyclamen_fc1_weight[i][j] * obs[j];
         }
         fc1_out[i] = Swish(sum);
      }

      // LSTM: input 128 + hidden 64 → gates 256
      std::vector<float> gates(256, 0.f);
      // input→hidden
      for(int i = 0; i < 256; ++i) {
         float s = m_cyclamen_b_ih[i];
         for(int j = 0; j < 128; ++j) s += m_cyclamen_w_ih[i][j] * fc1_out[j];
         gates[i] = s;
      }
      // hidden→hidden
      for(int i = 0; i < 256; ++i) {
         float s = m_cyclamen_b_hh[i];
         for(int j = 0; j < 64; ++j) s += m_cyclamen_w_hh[i][j] * m_cyclamen_hidden[j];
         gates[i] += s;
      }
      // Split gates in ONNX order [i | o | f | g]
      int hs = 64;
      float* i_gate = gates.data();
      float* o_gate = gates.data() + hs;
      float* f_gate = gates.data() + 2*hs;
      float* g_gate = gates.data() + 3*hs;

      // Allocate next state buffers
      std::vector<float> next_cell(hs);
      std::vector<float> next_hidden(hs);

      // Compute new cell & hidden
      for(int k = 0; k < hs; ++k) {
         float i = Sigmoid(i_gate[k]);
         float f = Sigmoid(f_gate[k]);
         float g = std::tanh(g_gate[k]);
         float o = Sigmoid(o_gate[k]);
         next_cell[k]   = f * m_cyclamen_cell[k] + i * g;
         next_hidden[k] = o * std::tanh(next_cell[k]);
      }
      // Save LSTM state
      m_cyclamen_cell   = next_cell;
      m_cyclamen_hidden = next_hidden;

      // Output head: hidden 64 → 6 logits
      std::vector<float> logits(6, 0.f);
      for(int a = 0; a < 6; ++a) {
         float s = m_cyclamen_out_b[a];
         for(int j = 0; j < 64; ++j)
            s += m_cyclamen_out_w[a][j] * m_cyclamen_hidden[j];
         logits[a] = s;
      }
      // Mask invalid actions
      for(size_t a = 0; a < action_mask.size() && a < logits.size(); ++a) {
         if(action_mask[a] < 0.5f) logits[a] = logits[a] - 1e8f;
      }
      std::vector<float> probs = Softmax(logits);
      if(deterministic) {
         // cast the iterator difference to int
         int best = static_cast<int>(
            std::max_element(probs.begin(), probs.end())
         - probs.begin()
         );
         return std::vector<float>(1, static_cast<float>(best));
      } else {
         float r = RandomFloat(1.f);
         float cumsum = 0.f;
         int sel = 0;
         for(int i = 0; i < 6; ++i) {
            cumsum += probs[i];
            if(r <= cumsum) { sel = i; break; }
         }
         return std::vector<float>(1, static_cast<float>(sel));
      }
   }
   else { // Discrete branch for DAISY, LILLY or TULIP.
      if(m_eType == DAISY) {
         // For DAISY: expect 24-dim observation.
         int expectedDim = 24;
         if((int)obs.size() != expectedDim) {
            std::cerr << "[Forward] Daisy: observation dimension mismatch!\n";
            return std::vector<float>(1, 0.f);
         }
         // Hidden layers: two layers of size 512.
         if(m_fc1_weight.empty() || m_fc1_weight[0].size() != (unsigned)expectedDim ||
            m_fc1_weight.size() < 512 || m_fc1_bias.size() < 512) {
            std::cerr << "[Forward] Daisy: fc1 not loaded or mismatch!\n";
            return std::vector<float>(1, 0.f);
         }
         std::vector<float> hidden1(512, 0.f);
         for(int i = 0; i < 512; i++) {
            float sum = m_fc1_bias[i];
            for(int j = 0; j < expectedDim; j++) {
               sum += m_fc1_weight[i][j] * obs[j];
            }
            float s = Sigmoid(sum);
            hidden1[i] = sum * s;
         }
         if(m_fc2_weight.size() < 512 || m_fc2_weight[0].size() < 512 || m_fc2_bias.size() < 512) {
            std::cerr << "[Forward] Daisy: fc2 not loaded or mismatch!\n";
            return std::vector<float>(1, 0.f);
         }
         std::vector<float> hidden2(512, 0.f);
         for(int i = 0; i < 512; i++) {
            float sum = m_fc2_bias[i];
            for(int j = 0; j < 512; j++) {
               sum += m_fc2_weight[i][j] * hidden1[j];
            }
            float s = Sigmoid(sum);
            hidden2[i] = sum * s;
         }
         if(m_policy_weight.size() < 6 || m_policy_weight[0].size() < 512 ||
            m_policy_bias.size() < 6) {
            std::cerr << "[Forward] Daisy: policy not loaded!\n";
            return std::vector<float>(1, 0.f);
         }
         std::vector<float> logits(6, 0.f);
         for(int a = 0; a < 6; a++) {
            float sum = m_policy_bias[a];
            for(int i = 0; i < 512; i++) {
               sum += m_policy_weight[a][i] * hidden2[i];
            }
            logits[a] = sum;
         }
         // Apply action mask.
         std::vector<float> maskedLogits = logits;
         for(size_t a = 0; a < action_mask.size() && a < 6; a++) {
            if(action_mask[a] < 0.5f) {
               maskedLogits[a] = logits[a] - 1e8f;
            }
         }
         std::vector<float> probs = Softmax(maskedLogits);
         if(deterministic) {
            int best = 0;
            float bestVal = probs[0];
            for(int i = 1; i < 6; i++) {
               if(probs[i] > bestVal) {
                  bestVal = probs[i];
                  best = i;
               }
            }
            return std::vector<float>(1, static_cast<float>(best));
         } else {
            float r = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
            float cumsum = 0.f;
            int sel = 0;
            for(int i = 0; i < 6; i++) {
               cumsum += probs[i];
               if(r <= cumsum) {
                  sel = i;
                  break;
               }
            }
            return std::vector<float>(1, static_cast<float>(sel));
         }
      }
      else if(m_eType == LILLY) {
         // For LILLY: expect 4-dim observation.
         int expectedDim = 4;
         if(obs.size() != 4) {
            std::cerr << "[Forward] Lilly: observation dimension mismatch!\n";
            return std::vector<float>(1, 0.f);
         }
         // Hidden layers: two layers of size 512.
         if(m_fc1_weight.empty() || m_fc1_weight[0].size() != (unsigned)expectedDim ||
            m_fc1_weight.size() < 5 || m_fc1_bias.size() < 512) {
            std::cerr << "[Forward] Lilly: fc1 not loaded or mismatch!\n";
            return std::vector<float>(1, 0.f);
         }
         std::vector<float> hidden1(512, 0.f);
         for(int i = 0; i < 512; i++) {
            float sum = m_fc1_bias[i];
            for(int j = 0; j < expectedDim; j++) {
               sum += m_fc1_weight[i][j] * obs[j];
            }
            float s = Sigmoid(sum);
            hidden1[i] = sum * s;
         }
         if(m_fc2_weight.size() < 512 || m_fc2_weight[0].size() < 512 || m_fc2_bias.size() < 512) {
            std::cerr << "[Forward] Lilly: fc2 not loaded or mismatch!\n";
            return std::vector<float>(1, 0.f);
         }
         std::vector<float> hidden2(512, 0.f);
         for(int i = 0; i < 512; i++) {
            float sum = m_fc2_bias[i];
            for(int j = 0; j < 512; j++) {
               sum += m_fc2_weight[i][j] * hidden1[j];
            }
            float s = Sigmoid(sum);
            hidden2[i] = sum * s;
         }
         if(m_policy_weight.size() < 6 || m_policy_weight[0].size() < 512 ||
            m_policy_bias.size() < 6) {
            std::cerr << "[Forward] Lilly: policy not loaded!\n";
            return std::vector<float>(1, 0.f);
         }
         std::vector<float> logits(6, 0.f);
         for(int a = 0; a < 6; a++) {
            float sum = m_policy_bias[a];
            for(int i = 0; i < 512; i++) {
               sum += m_policy_weight[a][i] * hidden2[i];
            }
            logits[a] = sum;
         }
         // Apply action mask.
         std::vector<float> maskedLogits = logits;
         for(size_t a = 0; a < action_mask.size() && a < 6; a++) {
            if(action_mask[a] < 0.5f) {
               maskedLogits[a] = logits[a] - 1e8f;
            }
         }
         std::vector<float> probs = Softmax(maskedLogits);
         if(deterministic) {
            int best = 0;
            float bestVal = probs[0];
            for(int i = 1; i < 6; i++) {
               if(probs[i] > bestVal) {
                  bestVal = probs[i];
                  best = i;
               }
            }
            return std::vector<float>(1, static_cast<float>(best));
         } else {
            float r = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
            float cumsum = 0.f;
            int sel = 0;
            for(int i = 0; i < 6; i++) {
               cumsum += probs[i];
               if(r <= cumsum) {
                  sel = i;
                  break;
               }
            }
            return std::vector<float>(1, static_cast<float>(sel));
         }
      }
      else if(m_eType == TULIP) {
         // For TULIP: expect 4-dim observation.
         int expectedDim = 4;
         if(obs.size() != 4) {
            std::cerr << "[Forward] Tulip: observation dimension mismatch!\n";
            return std::vector<float>(1, 0.f);
         }
         // Hidden layers: two layers of size 128.
         if(m_fc1_weight.empty() || m_fc1_weight[0].size() != (unsigned)expectedDim ||
            m_fc1_weight.size() < 5 || m_fc1_bias.size() < 128) {
            std::cerr << "[Forward] Tulip: fc1 not loaded or mismatch!\n";
            return std::vector<float>(1, 0.f);
         }
         std::vector<float> hidden1(128, 0.f);
         for(int i = 0; i < 128; i++) {
            float sum = m_fc1_bias[i];
            for(int j = 0; j < expectedDim; j++) {
               sum += m_fc1_weight[i][j] * obs[j];
            }
            float s = Sigmoid(sum);
            hidden1[i] = sum * s;
         }
         if(m_policy_weight.size() < 6 || m_policy_weight[0].size() < 128 ||
            m_policy_bias.size() < 6) {
            std::cerr << "[Forward] Tulip: policy not loaded!\n";
            return std::vector<float>(1, 0.f);
         }
         std::vector<float> logits(6, 0.f);
         for(int a = 0; a < 6; a++) {
            float sum = m_policy_bias[a];
            for(int i = 0; i < 128; i++) {
               sum += m_policy_weight[a][i] * hidden1[i];
            }
            logits[a] = sum;
         }
         // Apply action mask.
         std::vector<float> maskedLogits = logits;
         for(size_t a = 0; a < action_mask.size() && a < 6; a++) {
            if(action_mask[a] < 0.5f) {
               maskedLogits[a] = logits[a] - 1e8f;
            }
         }
         std::vector<float> probs = Softmax(maskedLogits);
         if(deterministic) {
            int best = 0;
            float bestVal = probs[0];
            for(int i = 1; i < 6; i++) {
               if(probs[i] > bestVal) {
                  bestVal = probs[i];
                  best = i;
               }
            }
            return std::vector<float>(1, static_cast<float>(best));
         } else {
            float r = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
            float cumsum = 0.f;
            int sel = 0;
            for(int i = 0; i < 6; i++) {
               cumsum += probs[i];
               if(r <= cumsum) {
                  sel = i;
                  break;
               }
            }
            return std::vector<float>(1, static_cast<float>(sel));
         }
      }
   }
   return std::vector<float>(1, 0.f);
}

