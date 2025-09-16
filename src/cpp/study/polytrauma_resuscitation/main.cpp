/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "HemorrhageResuscitationAlgorithms.h"

#include "cdm/utils/FileUtils.h"

int main(int argc, char* argv[])
{
  // ---------- Output location ----------
  const std::string out_dir = "./test_results/studies/polytrauma_resuscitation/hemorrhage_algo_data";
  // ensure directory exists; ignore errors if not available
  if (!CreatePath(out_dir))
  {
    std::cerr << "Unable to create out_dir: " << out_dir;
    return 1;
  }

  std::vector<PulseEngineThreadController::Simulation*> sims;
  PulseEngineThreadController ctrl(out_dir + "/HemorrhageResuscitation.log");
  ctrl.GetLogger()->LogToConsole(true);

  const std::string stateFilename = out_dir + "/hemorrhage_resuscitation.json";
  if (!HemorrhageResuscitationAlgorithms::CreateInitialHemorrhageState(
    *ctrl.GetLogger(),
    stateFilename,
    0.20, 10.0, // phase 1 target blood volume % loss /duration (min)
    0.20, 30.0, // phase 2 target blood volume % loss /duration (min)
    30.0)) // steps_s
  {
    ctrl.Fatal("Unable to create base patient; aborting execution.");
    return 1;
  }

  // Create a directory for our csv/logs
  std::string outputsDir = out_dir + "/outputs";
  if (!CreatePath(outputsDir))
  {
    std::cerr << "Unable to create out_dir: " << outputsDir;
    return 1;
  }

  bool test = false;
  if (test)
  {
    HemorrhageResuscitationAlgorithms::Configuration cfg;
    // resus_SA500_SD300_DG30_NEM0.5_NES0.05_HTHI80_HTLO65
    cfg.saline_mL = 500;
    cfg.saline_dur_s = 300;
    cfg.drip_gap_s = 30;
    cfg.ne_max = 0.5;
    cfg.ne_step = 0.05;
    cfg.hyper_thr_mmHg = 80;
    cfg.hypo_thr_mmHg = 65;
    sims.push_back(new HemorrhageResuscitationAlgorithms(stateFilename, outputsDir, cfg, *ctrl.GetLogger()));
  }
  else
  {
    // ---------- Parameter grids ----------
    // Saline bolus volume (mL): low / mid / high
    const std::vector<double> saline_amounts = { 500.0, 1000.0, 1500.0 };

    // Saline infusion time (seconds): 1 / 10 / 20 minutes
    const std::vector<int>    saline_durations_s = { 5 * 60, 15 * 60 };

    // Hypotension threshold (mmHg): low / mid / high
    const std::vector<int>    hypo_thresholds = { 55, 65 };

    // Hypertension threshold (mmHg): low / mid / high
    const std::vector<int>    hyper_thresholds = { 80, 90 };

    // NE drip reassessment cadence (seconds): fast / medium / slow
    const std::vector<int>    drip_cooldowns_s = { 30, 180 };

    // NE max dose cap (mcg/kg/min): conservative / moderate / aggressive
    const std::vector<double> ne_caps = { 0.05, 0.30, 0.50 };

    // NE step per titration (mcg/kg/min): fine / medium / coarse
    const std::vector<double> ne_steps = { 0.01, 0.05 };

    for (double saline_mL : saline_amounts)
      for (int saline_dur_s : saline_durations_s)
        for (int hypo_thr : hypo_thresholds)
          for (int hyper_thr : hyper_thresholds)
            for (int drip_gap_s : drip_cooldowns_s)
              for (double ne_max : ne_caps)
                for (double ne_step : ne_steps)
                {
                  HemorrhageResuscitationAlgorithms::Configuration cfg;
                  cfg.saline_mL = saline_mL;
                  cfg.saline_dur_s = saline_dur_s;
                  cfg.hyper_thr_mmHg = hyper_thr;
                  cfg.hypo_thr_mmHg = hypo_thr;
                  cfg.drip_gap_s = drip_gap_s;
                  cfg.ne_max = ne_max;
                  cfg.ne_step = ne_step;
                  sims.push_back(new HemorrhageResuscitationAlgorithms(stateFilename, outputsDir, cfg, *ctrl.GetLogger()));
                }
  }

  ctrl.Run(sims);

  return 0;
}
