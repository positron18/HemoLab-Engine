/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

//==================================================================================================
// EXTENDED HEMORRHAGE STUDY RUNNER
// Purpose: Systematic exploration of hemorrhage severity and rate effects
// 
// Study 1 (SEVERITY): Dose-response across 10-60% blood loss (biphasic protocol)
// Study 2 (RATE): Rate sensitivity at fixed 40% blood loss (monophasic protocol)
//
// Patient: Soldier profile only
// Observation: 30 minutes post-hemorrhage (survivors logged, deaths logged if earlier)
// Sampling: 5-second resolution
//==================================================================================================

#include "engine/PulseEngineThreadController.h"

#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEDataRequestTracker.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/system/physiology/SERespiratorySystem.h"
#include "cdm/system/physiology/SEBloodChemistrySystem.h"
#include "cdm/patient/actions/SEHemorrhage.h"
#include "cdm/patient/SEPatient.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarPressureTimePerVolume.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarAmountPerVolume.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/utils/FileUtils.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <sstream>
#include <iomanip>
#include <filesystem>

//==================================================================================================
// PATH RESOLUTION
//==================================================================================================
std::string ResolvePulseDataPath(const std::string& relativePath) {
    namespace fs = std::filesystem;
    
    // Strategy 1: Try current working directory
    fs::path path1 = fs::current_path() / fs::path(relativePath);
    if (fs::exists(path1)) {
        return path1.string();
    }
    
    // Strategy 2: Try relative to executable location
    #ifdef _WIN32
        char exePath[MAX_PATH];
        GetModuleFileNameA(NULL, exePath, MAX_PATH);
        fs::path exeDir = fs::path(exePath).parent_path();
        fs::path path2 = exeDir / fs::path(relativePath);
        if (fs::exists(path2)) {
            return path2.string();
        }
    #endif
    
    // Strategy 3: Try known install location
    fs::path installBase("C:/A_ResearchLocal_Git/kitware-pulse-engine-build/install/bin");
    fs::path path3 = installBase / fs::path(relativePath);
    if (fs::exists(path3)) {
        return path3.string();
    }
    
    return relativePath;
}

//==================================================================================================
// CONFIGURATION
//==================================================================================================
namespace ExtendedStudyConfig {

    //----------------------------------------------------------------------------------------------
    // STUDY MODE SELECTION - CHANGE THIS TO SWITCH STUDIES
    //----------------------------------------------------------------------------------------------
    enum class StudyMode {
        SEVERITY,   // Study 1: Dose-response (10-60% blood loss, biphasic)
        RATE        // Study 2: Rate sensitivity (40% at different rates, monophasic)
    };
    
    // >>> CHANGE THIS TO RUN DIFFERENT STUDY <<<
    constexpr StudyMode ACTIVE_STUDY = StudyMode::SEVERITY;
    
    //----------------------------------------------------------------------------------------------
    // PATHS AND TIMING
    //----------------------------------------------------------------------------------------------
    constexpr const char* SOLDIER_STATE = "states/Soldier@0s.json";
    
    // Output directories (separate per study)
    constexpr const char* OUTPUT_DIR_SEVERITY = "./test_results/studies/polytrauma_resuscitation/severity_study";
    constexpr const char* OUTPUT_DIR_RATE     = "./test_results/studies/polytrauma_resuscitation/rate_study";
    
    // Simulation parameters
    constexpr double SIMULATION_STEP_S = 5.0;           // 5-second resolution
    constexpr double POST_HEMORRHAGE_OBSERVATION_S = 1800.0;  // 30 minutes post-hemorrhage
    
    //----------------------------------------------------------------------------------------------
    // HEMORRHAGE SCENARIO DEFINITION
    //----------------------------------------------------------------------------------------------
    struct HemorrhageScenario {
        double phase1_pct;      // First phase blood loss (fraction, e.g., 0.20 = 20%)
        double phase1_min;      // First phase duration (minutes)
        double phase2_pct;      // Second phase blood loss (fraction) - ignored if monophasic
        double phase2_min;      // Second phase duration (minutes) - ignored if monophasic
        bool monophasic;        // If true, use single constant rate (phase1 only)
        std::string label;
        std::string description;
    };
    
    //----------------------------------------------------------------------------------------------
    // STUDY 1: SEVERITY DOSE-RESPONSE (Biphasic Protocol)
    // - Rapid phase: 2%/min (capped at 20% total in rapid phase)
    // - Slow phase: 0.67%/min (additional blood loss)
    // - Observation: 30 min post-hemorrhage
    //----------------------------------------------------------------------------------------------
    const std::vector<HemorrhageScenario> SEVERITY_SCENARIOS = {
        // phase1%, phase1_min, phase2%, phase2_min, mono, label, description
        {0.10,  5.0, 0.00,  0.0, false, "S1_10pct", "10% blood loss (rapid phase only, 5 min)"},
        {0.20, 10.0, 0.00,  0.0, false, "S2_20pct", "20% blood loss (rapid phase only, 10 min)"},
        {0.20, 10.0, 0.10, 15.0, false, "S3_30pct", "30% blood loss (20% rapid + 10% slow)"},
        {0.20, 10.0, 0.20, 30.0, false, "S4_40pct", "40% blood loss (20% rapid + 20% slow) - Validation baseline"},
        {0.20, 10.0, 0.30, 45.0, false, "S5_50pct", "50% blood loss (20% rapid + 30% slow)"},
        {0.20, 10.0, 0.40, 60.0, false, "S6_60pct", "60% blood loss (20% rapid + 40% slow)"},
    };
    
    //----------------------------------------------------------------------------------------------
    // STUDY 2: RATE SENSITIVITY (Monophasic Protocol, Fixed 40% Blood Loss)
    // - Constant hemorrhage rate throughout
    // - Observation: 30 min post-hemorrhage
    //----------------------------------------------------------------------------------------------
    const std::vector<HemorrhageScenario> RATE_SCENARIOS = {
        // phase1% = total loss, phase1_min = total duration (rate = loss/duration)
        // phase2 ignored for monophasic
        {0.40, 80.0, 0.0, 0.0, true, "R1_0.5pct_min", "40% at 0.5%/min over 80 min (slow GI bleed)"},
        {0.40, 40.0, 0.0, 0.0, true, "R2_1.0pct_min", "40% at 1.0%/min over 40 min (moderate bleed)"},
        {0.40, 20.0, 0.0, 0.0, true, "R3_2.0pct_min", "40% at 2.0%/min over 20 min (rapid trauma)"},
        {0.40, 10.0, 0.0, 0.0, true, "R4_4.0pct_min", "40% at 4.0%/min over 10 min (severe trauma)"},
    };
}

//==================================================================================================
// EXTENDED STUDY SIMULATION CLASS
//==================================================================================================
class ExtendedStudySimulation : public PulseEngineThreadController::Simulation
{
public:
    ExtendedStudySimulation(
        const ExtendedStudyConfig::HemorrhageScenario& scenario,
        const std::string& outputDir,
        const std::string& patientStateFile,
        Logger& status)
        : PulseEngineThreadController::Simulation(status)
        , m_Scenario(scenario)
        , m_OutputDir(outputDir)
        , m_PatientStateFile(patientStateFile)
    {
        m_BaseName = std::string("ExtStudy_") + scenario.label;
    }

    bool Execute() override
    {
        m_csvFilename = m_OutputDir + "/" + m_BaseName + ".csv";
        m_logFilename = m_OutputDir + "/" + m_BaseName + ".log";

        m_Pulse = CreatePulseEngine();
        m_Pulse->GetLogger()->LogToConsole(false);
        m_Pulse->GetLogger()->SetLogFile(m_logFilename);

        // Log scenario info
        std::stringstream ss;
        ss << "=== EXTENDED HEMORRHAGE STUDY ===" << "\n"
           << "Label: " << m_Scenario.label << "\n"
           << "Description: " << m_Scenario.description << "\n"
           << "Protocol: " << (m_Scenario.monophasic ? "Monophasic (constant rate)" : "Biphasic (rapid + slow)") << "\n";
        
        if (m_Scenario.monophasic) {
            double rate_pct_per_min = (m_Scenario.phase1_pct * 100.0) / m_Scenario.phase1_min;
            ss << "Total Loss: " << (m_Scenario.phase1_pct * 100) << "%" << "\n"
               << "Duration: " << m_Scenario.phase1_min << " min" << "\n"
               << "Rate: " << std::fixed << std::setprecision(2) << rate_pct_per_min << " %/min" << "\n";
        } else {
            ss << "Phase 1 (Rapid): " << (m_Scenario.phase1_pct * 100) << "% over " << m_Scenario.phase1_min << " min\n"
               << "Phase 2 (Slow): " << (m_Scenario.phase2_pct * 100) << "% over " << m_Scenario.phase2_min << " min\n"
               << "Total Loss: " << ((m_Scenario.phase1_pct + m_Scenario.phase2_pct) * 100) << "%" << "\n";
        }
        ss << "Post-hemorrhage observation: " << (ExtendedStudyConfig::POST_HEMORRHAGE_OBSERVATION_S / 60.0) << " min" << "\n"
           << "Sampling resolution: " << ExtendedStudyConfig::SIMULATION_STEP_S << " s" << "\n"
           << "==================================";
        m_Pulse->GetLogger()->Info(ss.str());

        // Load patient state
        m_Pulse->GetLogger()->Info("Loading patient state: " + m_PatientStateFile);
        if (!m_Pulse->SerializeFromFile(m_PatientStateFile)) {
            m_Reports.push_back("Failed to load patient state: " + m_PatientStateFile);
            return false;
        }
        
        double state_time_min = m_Pulse->GetSimulationTime(TimeUnit::s) / 60.0;
        std::stringstream ss_info;
        ss_info << "Patient state loaded (includes " << std::fixed << std::setprecision(1) 
                << state_time_min << " min stabilization)";
        m_Pulse->GetLogger()->Info(ss_info.str());

        // Configure data requests
        ConfigureDataRequests();

        // Execute hemorrhage protocol
        if (!ExecuteHemorrhageProtocol()) {
            m_Pulse->GetLogger()->Warning("ExecuteHemorrhageProtocol returned false - logging final status");
            LogFinalStatus();
            return true;  // Return true to allow logging even on early death
        }

        // Post-hemorrhage observation period
        if (!ObservePostHemorrhage()) {
            m_Pulse->GetLogger()->Warning("ObservePostHemorrhage returned false - logging final status");
            LogFinalStatus();
            return true;
        }

        // Log final status
        LogFinalStatus();
        return true;
    }

protected:
    void StopCheck() override
    {
        // Check for fatal events
        if (m_Pulse->GetEventManager().IsEventActive(eEvent::CardiovascularCollapse)) {
            m_StopRequested = true;
            m_DeathReason = "Cardiovascular Collapse";
        }
        if (m_Pulse->GetEventManager().IsEventActive(eEvent::IrreversibleState)) {
            m_StopRequested = true;
            m_DeathReason = "Irreversible State";
        }
        
        // Manual death criteria
        const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
        
        if (map < 20.0) {
            m_StopRequested = true;
            m_DeathReason = "Severe Hypotension (MAP < 20 mmHg)";
        }
        if (hr < 20.0) {
            m_StopRequested = true;
            m_DeathReason = "Severe Bradycardia (HR < 20 bpm)";
        }
    }

    bool AdvanceAndTrackTime_s(double time_s)
    {
        if (m_StopRequested)
        {
            m_Pulse->GetLogger()->Info("AdvanceAndTrackTime_s: Skipping - stop already requested (" + m_DeathReason + ")");
            return false;
        }
            
        double dT_s = m_Pulse->GetTimeStep(TimeUnit::s);
        int count = static_cast<int>(time_s / dT_s);
        for (int i = 0; i < count; i++)
        {
            if (!m_Pulse->AdvanceModelTime())
            {
                double sim_time = m_Pulse->GetSimulationTime(TimeUnit::s);
                m_Pulse->GetLogger()->Error("AdvanceModelTime() returned false at simulation time: " + 
                    std::to_string(sim_time) + " s (iteration " + std::to_string(i) + "/" + std::to_string(count) + ")");
                m_DeathReason = "Engine Error (AdvanceModelTime failed)";
                m_DeathTime_s = sim_time;
                return false;
            }
            StopCheck();
            if (m_StopRequested)
            {
                m_Pulse->GetLogger()->Info("AdvanceAndTrackTime_s: Stop requested during advance (" + m_DeathReason + ")");
                return false;
            }
        }
        return true;
    }

private:
    void ConfigureDataRequests()
    {
        SEDataRequestManager drm(m_Pulse->GetLogger());
        drm.Clear();

        // Cardiovascular - Core hemodynamics
        drm.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
        drm.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);
        drm.CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit::L_Per_min);
        drm.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("CentralVenousPressure", PressureUnit::mmHg);

        // Cardiac function & preload
        drm.CreatePhysiologyDataRequest("HeartStrokeVolume", VolumeUnit::mL);
        drm.CreatePhysiologyDataRequest("HeartEjectionFraction");
        drm.CreatePhysiologyDataRequest("DiastolicLeftHeartPressure", PressureUnit::mmHg);   // LVEDP
        drm.CreatePhysiologyDataRequest("DiastolicRightHeartPressure", PressureUnit::mmHg);  // RVEDP

        // Pulmonary hemodynamics
        drm.CreatePhysiologyDataRequest("PulmonaryMeanArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("PulmonarySystolicArterialPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("PulmonaryDiastolicArterialPressure", PressureUnit::mmHg);

        // Vascular resistance & perfusion
        drm.CreatePhysiologyDataRequest("SystemicVascularResistance", PressureTimePerVolumeUnit::mmHg_s_Per_mL);
        drm.CreatePhysiologyDataRequest("PulmonaryVascularResistance", PressureTimePerVolumeUnit::mmHg_s_Per_mL);
        drm.CreatePhysiologyDataRequest("PeripheralPerfusionIndex");

        // Hemorrhage tracking
        drm.CreatePhysiologyDataRequest("TotalHemorrhageRate", VolumePerTimeUnit::mL_Per_s);
        drm.CreatePhysiologyDataRequest("TotalHemorrhagedVolume", VolumeUnit::mL);

        // Oxygen/Perfusion
        drm.CreatePhysiologyDataRequest("OxygenSaturation");
        drm.CreatePhysiologyDataRequest("ArterialOxygenPressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("ArterialCarbonDioxidePressure", PressureUnit::mmHg);
        drm.CreatePhysiologyDataRequest("RespirationRate", FrequencyUnit::Per_min);

        // Blood chemistry  
        drm.CreatePhysiologyDataRequest("HemoglobinContent", MassUnit::g);
        drm.CreatePhysiologyDataRequest("BloodPH");
        drm.CreatePhysiologyDataRequest("BaseExcess", AmountPerVolumeUnit::mEq_Per_L);
        
        // Electrolytes and metabolites (Aorta compartment)
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Potassium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Sodium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Calcium", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Chloride", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Glucose", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Lactate", "Molarity", AmountPerVolumeUnit::mmol_Per_L);
        drm.CreateLiquidCompartmentDataRequest("Aorta", "Bicarbonate", "Molarity", AmountPerVolumeUnit::mmol_Per_L);

        drm.SetResultsFilename(m_csvFilename);
        m_Pulse->GetDataRequestTracker().SetupDataRequests(drm);
    }

    bool ExecuteHemorrhageProtocol()
    {
        const double V0_mL = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        m_InitialBloodVolume_mL = V0_mL;  // Store for final status report
        m_Pulse->GetLogger()->Info("Initial blood volume: " + std::to_string(V0_mL) + " mL");
        
        m_HemorrhageStartTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
        LogCriticalTimepoint("BASELINE - Before Hemorrhage");

        if (m_Scenario.monophasic) {
            //------------------------------------------------------------------
            // MONOPHASIC: Single constant-rate hemorrhage
            //------------------------------------------------------------------
            if (!RunHemorrhagePhase("Hemorrhage", m_Scenario.phase1_pct,
                m_Scenario.phase1_min, V0_mL)) {
                m_Pulse->GetLogger()->Warning("ExecuteHemorrhageProtocol: Monophasic hemorrhage failed");
                return false;
            }
        } else {
            //------------------------------------------------------------------
            // BIPHASIC: Rapid phase then slow phase
            //------------------------------------------------------------------
            // Phase 1: Rapid
            if (m_Scenario.phase1_pct > 0.0) {
                if (!RunHemorrhagePhase("Phase1_Rapid", m_Scenario.phase1_pct,
                    m_Scenario.phase1_min, V0_mL)) {
                    m_Pulse->GetLogger()->Warning("ExecuteHemorrhageProtocol: Phase 1 (Rapid) failed");
                    return false;
                }
                LogCriticalTimepoint("TRANSITION - End of Rapid Phase");
            }
            
            // Phase 2: Slow
            if (m_Scenario.phase2_pct > 0.0) {
                if (!RunHemorrhagePhase("Phase2_Slow", m_Scenario.phase2_pct,
                    m_Scenario.phase2_min, V0_mL)) {
                    m_Pulse->GetLogger()->Warning("ExecuteHemorrhageProtocol: Phase 2 (Slow) failed");
                    return false;
                }
            }
        }

        // Stop hemorrhage
        StopHemorrhage();
        LogCriticalTimepoint("END OF HEMORRHAGE");
        
        m_HemorrhageEndTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
        double hemorrhage_duration_min = (m_HemorrhageEndTime_s - m_HemorrhageStartTime_s) / 60.0;
        m_Pulse->GetLogger()->Info("Hemorrhage protocol complete. Duration: " + 
            std::to_string(hemorrhage_duration_min) + " min");

        return true;
    }

    bool RunHemorrhagePhase(const char* phase_label, double loss_pct,
        double duration_min, double V0_mL)
    {
        std::stringstream ss;
        double rate_pct_per_min = (loss_pct * 100.0) / duration_min;
        ss << "[" << phase_label << "] Starting " << (loss_pct * 100)
           << "% loss over " << duration_min << " min (" 
           << std::fixed << std::setprecision(2) << rate_pct_per_min << " %/min)";
        m_Pulse->GetLogger()->Info(ss.str());
        m_Status.Info(ss.str());

        // Calculate hemorrhage parameters
        const double current_volume_start = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double amount_to_lose_mL = loss_pct * V0_mL;
        const double target_mL = current_volume_start - amount_to_lose_mL;
        const double rate_mL_per_min = amount_to_lose_mL / duration_min;

        SEHemorrhage hemorrhage;
        hemorrhage.SetCompartment(eHemorrhage_Compartment::VenaCava);
        hemorrhage.GetFlowRate().SetValue(rate_mL_per_min, VolumePerTimeUnit::mL_Per_min);

        if (!m_Pulse->ProcessAction(hemorrhage)) {
            m_Reports.push_back(std::string(phase_label) + ": Failed to start hemorrhage");
            return false;
        }

        m_Pulse->GetLogger()->Info(std::string("  Current BV: ") + std::to_string(current_volume_start) + " mL");
        m_Pulse->GetLogger()->Info(std::string("  Target BV: ") + std::to_string(target_mL) + " mL");
        m_Pulse->GetLogger()->Info(std::string("  Amount to lose: ") + std::to_string(amount_to_lose_mL) + " mL");
        m_Pulse->GetLogger()->Info(std::string("  Hemorrhage rate: ") + std::to_string(rate_mL_per_min) + " mL/min");

        // Run hemorrhage with monitoring
        double current_volume = current_volume_start;
        int step_count = 0;
        const int log_interval = static_cast<int>(60.0 / ExtendedStudyConfig::SIMULATION_STEP_S);  // Log every minute

        m_Pulse->GetLogger()->Info("Starting hemorrhage loop...");
        while (current_volume > target_mL) {
            if (!AdvanceAndTrackTime_s(ExtendedStudyConfig::SIMULATION_STEP_S)) {
                m_Pulse->GetLogger()->Warning("RunHemorrhagePhase: AdvanceAndTrackTime_s returned false at step " + 
                    std::to_string(step_count) + ", BV=" + std::to_string(current_volume) + " mL");
                return false;
            }

            current_volume = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
            step_count++;

            // Log every minute
            if (step_count % log_interval == 0) {
                LogCurrentStatus(phase_label);
            }

            // Check for patient collapse during hemorrhage
            if (m_StopRequested) {
                m_DeathTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
                m_Pulse->GetLogger()->Warning("Patient collapsed during " + std::string(phase_label));
                m_Survived = false;
                return false;
            }
        }

        ss.str(""); ss.clear();
        ss << "[" << phase_label << "] Complete. Current BV: " << current_volume << " mL";
        m_Pulse->GetLogger()->Info(ss.str());

        return true;
    }

    bool ObservePostHemorrhage()
    {
        m_Pulse->GetLogger()->Info("Beginning post-hemorrhage observation (30 min)...");
        m_Status.Info("Post-hemorrhage observation period (30 min)...");

        double elapsed_s = 0.0;
        const int log_interval = static_cast<int>(120.0 / ExtendedStudyConfig::SIMULATION_STEP_S);  // Log every 2 min
        int step_count = 0;

        while (!m_StopRequested && elapsed_s < ExtendedStudyConfig::POST_HEMORRHAGE_OBSERVATION_S) {
            if (!AdvanceAndTrackTime_s(ExtendedStudyConfig::SIMULATION_STEP_S)) {
                return false;
            }

            elapsed_s += ExtendedStudyConfig::SIMULATION_STEP_S;
            step_count++;

            // Periodic status logging
            if (step_count % log_interval == 0) {
                LogCurrentStatus("Observation");
            }

            // Check for death during observation
            if (m_StopRequested) {
                m_DeathTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
                m_Survived = false;
                m_Pulse->GetLogger()->Warning("Patient died during post-hemorrhage observation");
                return false;
            }
        }

        // Survived the observation period
        if (!m_StopRequested) {
            m_Survived = true;
            m_DeathReason = "Survived (30 min observation complete)";
            m_DeathTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
            LogCriticalTimepoint("END OF OBSERVATION - Survivor");
        }

        return true;
    }

    void LogCurrentStatus(const char* phase_label)
    {
        std::stringstream ss;
        const double sim_time_s = m_Pulse->GetSimulationTime(TimeUnit::s);
        const double time_since_hem_start_min = (sim_time_s - m_HemorrhageStartTime_s) / 60.0;
        const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
        const double bv = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double co = m_Pulse->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min);

        ss << "[t=" << std::fixed << std::setprecision(1) << std::setw(5) << time_since_hem_start_min << " min] "
           << "[" << phase_label << "] "
           << "BV: " << std::setw(6) << std::setprecision(0) << bv << " mL | "
           << "MAP: " << std::setw(5) << std::setprecision(1) << map << " mmHg | "
           << "HR: " << std::setw(5) << std::setprecision(1) << hr << " bpm | "
           << "CO: " << std::setw(4) << std::setprecision(2) << co << " L/min";
        
        m_Pulse->GetLogger()->Info(ss.str());
        m_Status.Info(ss.str());
    }
    
    void LogCriticalTimepoint(const std::string& label)
    {
        std::stringstream ss;
        const double sim_time_s = m_Pulse->GetSimulationTime(TimeUnit::s);
        const double time_since_hem_start_min = (sim_time_s - m_HemorrhageStartTime_s) / 60.0;
        
        const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
        const double bv = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double co = m_Pulse->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min);
        const double sv = m_Pulse->GetCardiovascularSystem()->GetHeartStrokeVolume(VolumeUnit::mL);
        const double svr = m_Pulse->GetCardiovascularSystem()->GetSystemicVascularResistance(PressureTimePerVolumeUnit::mmHg_s_Per_mL);

        ss << "\n*** " << label << " ***\n"
           << "    Time since hemorrhage start: " << std::fixed << std::setprecision(1) << time_since_hem_start_min << " min\n"
           << "    Blood Volume:    " << std::setw(7) << std::setprecision(1) << bv << " mL\n"
           << "    MAP:             " << std::setw(7) << std::setprecision(1) << map << " mmHg\n"
           << "    HR:              " << std::setw(7) << std::setprecision(1) << hr << " bpm\n"
           << "    CO:              " << std::setw(7) << std::setprecision(2) << co << " L/min\n"
           << "    SV:              " << std::setw(7) << std::setprecision(1) << sv << " mL\n"
           << "    SVR:             " << std::setw(7) << std::setprecision(3) << svr << " mmHg·s/mL";
        
        m_Pulse->GetLogger()->Info(ss.str());
        m_Status.Info(ss.str());
    }

    void LogFinalStatus()
    {
        std::stringstream ss;
        const double total_sim_time_min = m_Pulse->GetSimulationTime(TimeUnit::s) / 60.0;
        const double time_since_hem_start_min = (m_DeathTime_s - m_HemorrhageStartTime_s) / 60.0;
        
        double total_loss_pct = m_Scenario.monophasic ? 
            m_Scenario.phase1_pct : 
            (m_Scenario.phase1_pct + m_Scenario.phase2_pct);
        
        ss << "\n======================================" << "\n"
           << "        FINAL STATUS REPORT" << "\n"
           << "======================================" << "\n"
           << "Scenario: " << m_Scenario.label << "\n"
           << "Description: " << m_Scenario.description << "\n"
           << "--------------------------------------" << "\n"
           << "Outcome: " << (m_Survived ? "SURVIVED" : "DIED") << "\n"
           << "Reason: " << m_DeathReason << "\n"
           << "--------------------------------------" << "\n"
           << "Timing:" << "\n"
           << "  Total simulation time: " << std::fixed << std::setprecision(1) << total_sim_time_min << " min\n"
           << "  Time since hemorrhage start: " << time_since_hem_start_min << " min\n"
           << "--------------------------------------" << "\n"
           << "Protocol:" << "\n"
           << "  Target blood loss: " << (total_loss_pct * 100) << "%" << "\n";
        
        // Calculate actual blood loss using stored initial volume
        const double final_bv = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double actual_loss_mL = m_InitialBloodVolume_mL - final_bv;
        const double actual_loss_pct = (m_InitialBloodVolume_mL > 0) ? 
            (actual_loss_mL / m_InitialBloodVolume_mL) * 100.0 : 0.0;
        
        ss << "  Actual blood loss: " << std::setprecision(1) << actual_loss_pct << "% (" 
           << std::setprecision(0) << actual_loss_mL << " mL)" << "\n"
           << "--------------------------------------" << "\n"
           << "Final Hemodynamics:" << "\n"
           << "  MAP: " << m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg) << " mmHg\n"
           << "  HR:  " << m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min) << " bpm\n"
           << "  CO:  " << m_Pulse->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min) << " L/min\n"
           << "  BV:  " << final_bv << " mL\n"
           << "======================================";
        
        m_Pulse->GetLogger()->Info(ss.str());
        m_Status.Info(ss.str());
    }

    void StopHemorrhage()
    {
        SEHemorrhage hemorrhage;
        hemorrhage.SetCompartment(eHemorrhage_Compartment::VenaCava);
        hemorrhage.GetFlowRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_min);
        m_Pulse->ProcessAction(hemorrhage);
    }

    ExtendedStudyConfig::HemorrhageScenario m_Scenario;
    std::string m_OutputDir;
    std::string m_PatientStateFile;
    std::string m_DeathReason = "Unknown";
    double m_DeathTime_s = 0.0;
    double m_HemorrhageStartTime_s = 0.0;
    double m_HemorrhageEndTime_s = 0.0;
    double m_InitialBloodVolume_mL = 0.0;  // Store initial BV for final status
    bool m_Survived = false;
};

//==================================================================================================
// MAIN ENTRY POINT
//==================================================================================================
int main(int argc, char* argv[])
{
    using namespace ExtendedStudyConfig;

    // Determine study mode and scenarios
    const char* outputDir;
    const std::vector<HemorrhageScenario>* scenarios;
    std::string studyName;
    
    if (ACTIVE_STUDY == StudyMode::SEVERITY) {
        outputDir = OUTPUT_DIR_SEVERITY;
        scenarios = &SEVERITY_SCENARIOS;
        studyName = "SEVERITY DOSE-RESPONSE";
    } else {
        outputDir = OUTPUT_DIR_RATE;
        scenarios = &RATE_SCENARIOS;
        studyName = "RATE SENSITIVITY";
    }

    // Resolve patient state file path
    std::string patientStateFile = ResolvePulseDataPath(SOLDIER_STATE);
    
    // Verify the file exists
    if (!std::filesystem::exists(patientStateFile)) {
        std::cerr << "ERROR: Patient state file not found!" << std::endl;
        std::cerr << "  Looking for: " << SOLDIER_STATE << std::endl;
        std::cerr << "  Resolved to: " << patientStateFile << std::endl;
        std::cerr << "  Current working directory: " << std::filesystem::current_path() << std::endl;
        return 1;
    }

    // Create output directory
    if (!CreatePath(outputDir)) {
        std::cerr << "Unable to create output directory: " << outputDir << std::endl;
        return 1;
    }

    PulseEngineThreadController ctrl(std::string(outputDir) + "/ExtendedStudy.log");
    ctrl.GetLogger()->LogToConsole(true);

    ctrl.GetLogger()->Info("==========================================================");
    ctrl.GetLogger()->Info("EXTENDED HEMORRHAGE STUDY: " + studyName);
    ctrl.GetLogger()->Info("==========================================================");
    ctrl.GetLogger()->Info("Patient profile: Soldier");
    ctrl.GetLogger()->Info("Patient state file: " + patientStateFile);
    ctrl.GetLogger()->Info("Number of scenarios: " + std::to_string(scenarios->size()));
    ctrl.GetLogger()->Info("Sampling resolution: " + std::to_string(SIMULATION_STEP_S) + " s");
    ctrl.GetLogger()->Info("Post-hemorrhage observation: " + std::to_string(POST_HEMORRHAGE_OBSERVATION_S / 60.0) + " min");
    ctrl.GetLogger()->Info("Output directory: " + std::string(outputDir));
    ctrl.GetLogger()->Info("==========================================================");
    
    // List scenarios
    ctrl.GetLogger()->Info("Scenarios to run:");
    for (size_t i = 0; i < scenarios->size(); i++) {
        ctrl.GetLogger()->Info("  " + std::to_string(i + 1) + ". " + (*scenarios)[i].label + 
                               " - " + (*scenarios)[i].description);
    }
    ctrl.GetLogger()->Info("==========================================================");

    // Create simulations
    std::vector<PulseEngineThreadController::Simulation*> sims;
    for (const auto& scenario : *scenarios) {
        sims.push_back(new ExtendedStudySimulation(scenario, outputDir, patientStateFile, *ctrl.GetLogger()));
    }

    // Run all simulations
    ctrl.GetLogger()->Info("Starting simulations...");
    ctrl.Run(sims);
    ctrl.GetLogger()->Info("All simulations complete.");

    // Summary
    ctrl.GetLogger()->Info("\n==========================================================");
    ctrl.GetLogger()->Info("STUDY COMPLETE: " + studyName);
    ctrl.GetLogger()->Info("==========================================================");
    ctrl.GetLogger()->Info("Output directory: " + std::string(outputDir));
    ctrl.GetLogger()->Info("CSV files: ExtStudy_*.csv");
    ctrl.GetLogger()->Info("Log files: ExtStudy_*.log");
    ctrl.GetLogger()->Info("==========================================================");

    return 0;
}
