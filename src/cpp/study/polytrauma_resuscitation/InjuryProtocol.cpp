/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "engine/PulseEngineThreadController.h"
#include "InjuryProtocol.h"

#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEEngineTracker.h"
#include "cdm/engine/SEEventManager.h"

#include "cdm/patient/actions/SEHemorrhage.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/utils/FileUtils.h"

#include <sstream>
#include <cmath>

bool AdvanceAndTrackTime(PhysiologyEngine& engine, double time_s=-1)
{
  if (time_s <= 0)
  {
    if (!engine.AdvanceModelTime())  // Compute 1 time step
      return false;

    // Pull Track will pull data from the engine and append it to the file
    engine.GetEngineTracker()->TrackData(engine.GetSimulationTime(TimeUnit::s));
  }
  else
  {
    double dT_s = engine.GetTimeStep(TimeUnit::s);
    int count = static_cast<int>(time_s / dT_s);
    for (int i = 0; i < count; i++)
    {
      if (!engine.AdvanceModelTime())  // Compute 1 time step
        return false;

      // Pull Track will pull data from the engine and append it to the file
      engine.GetEngineTracker()->TrackData(engine.GetSimulationTime(TimeUnit::s));
    }
  }
  return true;
}

bool InjuryProtocol::CreateHemorrhageState(
  const InjuryConfig& cfg,
  const std::string& outputStateFile,
  const std::string& initialPatientState,
  double step_s,
  Logger& log)
{
    if (FileExists(outputStateFile)) {
        log.Info(outputStateFile + " already exists.");
        return true;
    }
  
    std::stringstream ss;
  
    // Validate output path is writable
    std::string parent_dir = outputStateFile.substr(0, outputStateFile.find_last_of("/\\"));
    if (!parent_dir.empty() && !FileExists(parent_dir)) {
        log.Error("Output directory does not exist: " + parent_dir);
        return false;
    }

    // Validate inputs
    if (cfg.phase1_loss_pct + cfg.phase2_loss_pct >= 0.60) {
        log.Error("Total hemorrhage >= 60% of V0; refusing to create state.");
        return false;
    }
  
    if (step_s <= 0.0 || cfg.phase1_duration_min <= 0.0 || cfg.phase2_duration_min <= 0.0) {
        log.Error("Invalid parameters: durations and step must be > 0.");
        return false;
    }
  
    // --- Create engine and load baseline ---
    auto pe = CreatePulseEngine(eModelType::HumanAdultWholeBody, &log);
    if (!pe->SerializeFromFile(initialPatientState)) {
        log.Error("Could not load initial state: " + initialPatientState);
        return false;
    }

    // --- Setup data requests ---
    auto& drm = pe->GetEngineTracker()->GetDataRequestManager();
    drm.Clear();
    drm.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
    drm.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);
    drm.CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit::mL_Per_min);
    drm.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
    drm.CreatePhysiologyDataRequest("HemoglobinContent", MassUnit::g);
    drm.CreatePhysiologyDataRequest("TotalHemorrhageRate", VolumePerTimeUnit::mL_Per_s);
    drm.CreatePhysiologyDataRequest("TotalHemorrhagedVolume", VolumeUnit::mL);

    std::string hemorrhage_csv = outputStateFile;
    hemorrhage_csv.replace(hemorrhage_csv.find(".json"), 5, "_hemorrhage.csv");
    drm.SetResultsFilename(hemorrhage_csv);
    // drm.SetSamplesPerSecond(1.0); No effect at this time

    log.Info("Hemorrhage phase data will be saved to: " + hemorrhage_csv);
    AdvanceAndTrackTime(*pe);

    // Capture initial blood volume
    const double V0_mL = pe->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
  
    // Compute targets and rates
    const double target1_mL = (1.0 - cfg.phase1_loss_pct) * V0_mL;
    const double target2_mL = (1.0 - (cfg.phase1_loss_pct + cfg.phase2_loss_pct)) * V0_mL;
    const double phase1_rate_mL_per_min = (cfg.phase1_loss_pct * V0_mL) / cfg.phase1_duration_min;
    const double phase2_rate_mL_per_min = (cfg.phase2_loss_pct * V0_mL) / cfg.phase2_duration_min;

    ss << "Creating hemorrhagic state:"
        << "\n  V0: " << V0_mL << " mL"
        << "\n  Phase 1: " << (cfg.phase1_loss_pct * 100) << "% over " << cfg.phase1_duration_min << " min"
        << "\n    Target: " << target1_mL << " mL"
        << "\n    Rate: " << phase1_rate_mL_per_min << " mL/min"
        << "\n  Phase 2: " << (cfg.phase2_loss_pct * 100) << "% over " << cfg.phase2_duration_min << " min"
        << "\n    Target: " << target2_mL << " mL"
        << "\n    Rate: " << phase2_rate_mL_per_min << " mL/min";
    log.Info(ss);
  
    // Set up hemorrhage action
    SEHemorrhage hemorrhage;
    hemorrhage.SetCompartment(eHemorrhage_Compartment::VenaCava);
  
    // Phase 1
    if (!RunHemorrhagePhase(*pe, "Phase1", phase1_rate_mL_per_min, target1_mL, V0_mL, step_s, log)) {
        log.Error("Phase 1 hemorrhage failed.");
        return false;
    }
  
    // Stabilization gap
    if (cfg.stabilize_gap_s > 0.0) {
    hemorrhage.GetFlowRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_min);
    if (!pe->ProcessAction(hemorrhage)) {
        log.Error("Failed to stop hemorrhage for stabilization.");
        return false;
    }
    if (!AdvanceAndTrackTime(*pe, cfg.stabilize_gap_s)) {
        log.Error("Failed to advance during stabilization.");
        return false;
    }
    log.Info("Stabilization gap complete.");
    }
  
    // Phase 2
    if (!RunHemorrhagePhase(*pe, "Phase2", phase2_rate_mL_per_min, target2_mL, V0_mL, step_s, log)) {
        log.Error("Phase 2 hemorrhage failed.");
        return false;
    }
  
    // Stop hemorrhage
    hemorrhage.GetFlowRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_min);
    if (!pe->ProcessAction(hemorrhage)) {
        log.Error("Failed to stop hemorrhage.");
        return false;
    }
  
    const double map_mmHg = pe->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
    ss << "Hemorrhage complete. Current MAP: " << map_mmHg << " mmHg";
    log.Info(ss);
  
    // Delay period
    if (cfg.delay_before_resus_s > 0.0) {
    log.Info("Starting delay period: " + std::to_string(static_cast<int>(cfg.delay_before_resus_s)) + " s");
    
    double elapsed = 0.0;
    while (elapsed + 1e-9 < cfg.delay_before_resus_s) {
        const double dt = std::min(step_s, cfg.delay_before_resus_s - elapsed);
        if (!AdvanceAndTrackTime(*pe, dt)) {
        log.Error("Failed to advance during delay.");
        return false;
        }
        elapsed += dt;
      
        if (static_cast<int>(elapsed) % 300 == 0) {  // Log every 5 minutes
        const double map = pe->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        ss << "[Delay] Elapsed: " << static_cast<int>(elapsed) << " s | MAP: " << map << " mmHg";
        log.Info(ss);
        }
    }
    log.Info("Delay period complete.");
    }
  
    // Save state
    if (!pe->SerializeToFile(outputStateFile)) {
        log.Error("Failed to serialize state to: " + outputStateFile);
        return false;
    }

    log.Info("Hemorrhage state saved to: " + outputStateFile);
    return true;
}

bool InjuryProtocol::RunHemorrhagePhase(
    PhysiologyEngine& pe,
    const char* phase_label,
    double flow_rate_mL_per_min,
    double target_volume_mL,
    double initial_volume_mL,
    double step_s,
    Logger& log)
{
    std::stringstream ss;

    // SAFEGUARD 1: Define minimum safe blood volume (typically 30-35% of V0)
    const double MIN_SAFE_VOLUME_ML = initial_volume_mL * 0.35;  // 35% of initial volume
    const double CRITICAL_VOLUME_ML = initial_volume_mL * 0.30;  // 30% absolute minimum

    // SAFEGUARD 2: Validate target isn't too aggressive
    if (target_volume_mL < MIN_SAFE_VOLUME_ML) {
        ss << "[" << phase_label << "] WARNING: Target volume (" << target_volume_mL
            << " mL) is below safe threshold (" << MIN_SAFE_VOLUME_ML << " mL). "
            << "Adjusting target to safe minimum.";
        log.Warning(ss.str());
        target_volume_mL = MIN_SAFE_VOLUME_ML;
    }

    SEHemorrhage hemorrhage;
    hemorrhage.SetCompartment(eHemorrhage_Compartment::VenaCava);
    hemorrhage.GetFlowRate().SetValue(flow_rate_mL_per_min, VolumePerTimeUnit::mL_Per_min);

    if (!pe.ProcessAction(hemorrhage)) {
        log.Error(std::string(phase_label) + ": Failed to set hemorrhage rate.");
        return false;
    }

    double current_volume = pe.GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
    const double max_duration_s = 7200.0;  // 2 hours max
    double elapsed_s = 0.0;

    while (current_volume > target_volume_mL) {
        if (!AdvanceAndTrackTime(pe, step_s)) {
            log.Error(std::string(phase_label) + ": Failed to advance time.");
            return false;
        }
        // SAFEGUARD 3: Check for critical volume BEFORE advancing
        if (current_volume <= CRITICAL_VOLUME_ML) {
            // Stop hemorrhage immediately
            hemorrhage.GetFlowRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_min);
            pe.ProcessAction(hemorrhage);

            ss.str(""); ss.clear();
            ss << "[" << phase_label << "] CRITICAL: Blood volume reached critical minimum ("
                << CRITICAL_VOLUME_ML << " mL). Stopping hemorrhage early for patient safety."
                << "\n  Current: " << current_volume << " mL"
                << "\n  Target: " << target_volume_mL << " mL"
                << "\n  Achieved: " << ((initial_volume_mL - current_volume) / initial_volume_mL * 100.0) << "% loss";
            log.Warning(ss.str());
            return true;  // Return success but with early termination
        }

        if (!AdvanceAndTrackTime(pe, step_s)) {
            log.Error(std::string(phase_label) + ": Failed to advance time.");
            return false;
        }

        elapsed_s += step_s;
        if (elapsed_s > max_duration_s) {
            ss.str(""); ss.clear();
            ss << "[" << phase_label << "] TIMEOUT: Could not reach target volume in "
                << max_duration_s << " s. Current: " << current_volume
                << " mL, Target: " << target_volume_mL << " mL";
            log.Error(ss.str());
            return false;
        }

        current_volume = pe.GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double pct_of_initial = (current_volume / initial_volume_mL) * 100.0;

        // SAFEGUARD 4: Slow down hemorrhage rate as we approach critical levels
        if (current_volume < MIN_SAFE_VOLUME_ML * 1.1) {  // Within 10% of safe minimum
            double reduced_rate = flow_rate_mL_per_min * 0.5;  // Reduce rate by 50%
            hemorrhage.GetFlowRate().SetValue(reduced_rate, VolumePerTimeUnit::mL_Per_min);
            pe.ProcessAction(hemorrhage);

            ss.str(""); ss.clear();
            ss << "[" << phase_label << "] CAUTION: Approaching safe minimum. Reducing hemorrhage rate to "
                << reduced_rate << " mL/min";
            log.Warning(ss.str());
        }

        ss << "[" << phase_label << "] BV: " << current_volume << " mL ("
            << pct_of_initial << "% of V0)";
        log.Info(ss);

        // SAFEGUARD 5: Check for negative volume (shouldn't happen, but safety check)
        if (current_volume < 0.0) {
            hemorrhage.GetFlowRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_min);
            pe.ProcessAction(hemorrhage);

            log.Error(std::string(phase_label) + ": FATAL - Blood volume became negative! Stopping simulation.");
            return false;
        }
    }

    log.Info(std::string(phase_label) + " complete.");
    return true;
}