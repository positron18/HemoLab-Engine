/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "engine/PulseEngineThreadController.h"

#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEDataRequestTracker.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/system/physiology/SERespiratorySystem.h"
#include "cdm/system/physiology/SEBloodChemistrySystem.h"
#include "cdm/patient/actions/SEHemorrhage.h"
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

// Robust path resolution - works from anywhere
std::string ResolvePulseDataPath(const std::string& relativePath) {
    namespace fs = std::filesystem;
    
    // Strategy 1: Try current working directory (for Visual Studio debugging)
    fs::path path1 = fs::current_path() / fs::path(relativePath);
    if (fs::exists(path1)) {
        return path1.string();
    }
    
    // Strategy 2: Try relative to executable location
    // (This works when running from command line)
    #ifdef _WIN32
        char exePath[MAX_PATH];
        GetModuleFileNameA(NULL, exePath, MAX_PATH);
        fs::path exeDir = fs::path(exePath).parent_path();
        fs::path path2 = exeDir / fs::path(relativePath);
        if (fs::exists(path2)) {
            return path2.string();
        }
    #endif
    
    // Strategy 3: Try known install location (hardcoded fallback)
    fs::path installBase("C:/A_ResearchLocal_Git/kitware-pulse-engine-build/install/bin");
    fs::path path3 = installBase / fs::path(relativePath);
    if (fs::exists(path3)) {
        return path3.string();
    }
    
    // If nothing works, return the original relative path and let it fail with error message
    return relativePath;
}

//==================================================================================================
// HEMORRHAGE INJURY TESTING CONFIGURATION
// This script tests various hemorrhage patterns WITHOUT any resuscitation
// Simulations run until patient death or cardiovascular collapse
//==================================================================================================

namespace InjuryTestConfig {
    // Output paths
    constexpr const char* OUTPUT_DIR = "./test_results/studies/polytrauma_resuscitation/injury_testing";
    
    // VALIDATION PATIENT STATES - Simple relative paths (resolved at runtime)
    constexpr const char* GROUP1_STATE = "states/validation_profiles/Group1_NoResus@0s.json";
    constexpr const char* GROUP2_STATE = "states/validation_profiles/Group2_Crystalloid@0s.json";
    constexpr const char* GROUP3_STATE = "states/validation_profiles/Group3_RBC@0s.json";
    constexpr const char* Soldier_STATE = "states/Soldier@0s.json";

    // >>> CHANGE THIS TO RUN A DIFFERENT GROUP <<<
    constexpr const char* DEFAULT_PATIENT_STATE = Soldier_STATE;  // <-- Use GROUP1, GROUP2, GROUP3, or Soldier_STATE

    constexpr double SIMULATION_STEP_S = 30.0;

    // Maximum simulation time (safety limit - 4 hours)
    constexpr double MAX_SIMULATION_TIME_S = 14400.0;

    // ========== HEMORRHAGE SCENARIOS TO TEST ==========
    struct HemorrhageScenario {
        double phase1_pct;
        double phase1_min;
        double phase2_pct;
        double phase2_min;
        double stabilize_gap_s;
        std::string label;
        std::string description;
    };

    // Single validation protocol matching experimental hemorrhage procedure:
    // 40% total blood loss: 20% over 10 min (fast phase) + 20% over 30 min (slow phase)
    // This matches the biphasic hemorrhage protocol from the validation manuscript
    const std::vector<HemorrhageScenario> SCENARIOS = {
        {0.20, 10.0, 0.20, 30.0, 0.0,
         "Validation_40pct_Biphasic",
         "Validation protocol: 40% hemorrhage (20% over 10min + 20% over 30min)"}
    };
}
//==================================================================================================
// Hemorrhage Testing Simulation Class
//==================================================================================================
class HemorrhageTestSimulation : public PulseEngineThreadController::Simulation
{
public:
    HemorrhageTestSimulation(
        const InjuryTestConfig::HemorrhageScenario& scenario,
        const std::string& outputDir,
        const std::string& patientStateFile,
        Logger& status)
        : PulseEngineThreadController::Simulation(status)
        , m_Scenario(scenario)
        , m_OutputDir(outputDir)
        , m_PatientStateFile(patientStateFile)
    {
        // Extract patient name from state file path
        // e.g., "./states/validation_profiles/Group1_NoResus@0s.json" -> "Group1_NoResus"
        std::string patientName = ExtractPatientNameFromPath(patientStateFile);
        m_BaseName = std::string("InjuryTest_") + scenario.label + "_" + patientName;
    }

    bool Execute() override
    {
        m_csvFilename = m_OutputDir + "/" + m_BaseName + ".csv";
        m_logFilename = m_OutputDir + "/" + m_BaseName + ".log";

        m_Pulse = CreatePulseEngine();
        m_Pulse->GetLogger()->LogToConsole(false);
        m_Pulse->GetLogger()->SetLogFile(m_logFilename);

        std::stringstream ss;
        ss << "=== HEMORRHAGE INJURY TEST ===" << "\n"
            << "Label: " << m_Scenario.label << "\n"
            << "Description: " << m_Scenario.description << "\n"
            << "Phase 1: " << (m_Scenario.phase1_pct * 100) << "% over "
            << m_Scenario.phase1_min << " min\n"
            << "Phase 2: " << (m_Scenario.phase2_pct * 100) << "% over "
            << m_Scenario.phase2_min << " min\n"
            << "Total Loss: " << ((m_Scenario.phase1_pct + m_Scenario.phase2_pct) * 100) << "%\n"
            << "NO RESUSCITATION - Testing natural progression\n"
            << "==============================";
        m_Pulse->GetLogger()->Info(ss.str());

        // Load initial patient state
        m_Pulse->GetLogger()->Info("Loading patient state: " + m_PatientStateFile);
        if (!m_Pulse->SerializeFromFile(m_PatientStateFile)) {
            m_Reports.push_back("Failed to load patient state: " + m_PatientStateFile);
            return false;
        }
        
        // Note: State includes 2-min stabilization period
        double state_time_min = m_Pulse->GetSimulationTime(TimeUnit::s) / 60.0;
        std::stringstream ss_info;
        ss_info << "Patient state loaded (includes " << std::fixed << std::setprecision(1) 
                << state_time_min << " min stabilization)";
        m_Pulse->GetLogger()->Info(ss_info.str());
        m_Pulse->GetLogger()->Info("All times reported as: Time since hemorrhage start (t=0 at hemorrhage onset)");

        // Configure data requests - comprehensive monitoring
        ConfigureDataRequests();

        // Execute hemorrhage protocol
        if (!ExecuteHemorrhageProtocol()) {
            return false;
        }

        // Monitor patient until death or max time
        if (!MonitorUntilDeath()) {
            return false;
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
    }

    // Helper method to advance simulation time
    bool AdvanceAndTrackTime_s(double time_s)
    {
        if (m_StopRequested)
            return false;
            
        double dT_s = m_Pulse->GetTimeStep(TimeUnit::s);
        int count = static_cast<int>(time_s / dT_s);
        for (int i = 0; i < count; i++)
        {
            if (!m_Pulse->AdvanceModelTime())
                return false;
            // Data tracking happens automatically via the data request tracker
            StopCheck();
            if (m_StopRequested)
                return false;
        }
        return true;
    }

private:
    // Helper function to extract patient name from state file path
    static std::string ExtractPatientNameFromPath(const std::string& filepath)
    {
        // Find last '/' or '\\' to get filename
        size_t lastSlash = filepath.find_last_of("/\\");
        std::string filename = (lastSlash != std::string::npos) ? filepath.substr(lastSlash + 1) : filepath;
        
        // Remove "@0s.json" suffix if present
        size_t atPos = filename.find('@');
        if (atPos != std::string::npos) {
            filename = filename.substr(0, atPos);
        }
        
        // Remove ".json" suffix if no @ was found
        size_t jsonPos = filename.find(".json");
        if (jsonPos != std::string::npos) {
            filename = filename.substr(0, jsonPos);
        }
        
        return filename;
    }
    
    void ConfigureDataRequests()
    {
        // Create a separate data request manager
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
        
        // Setup the tracker with our data requests
        m_Pulse->GetDataRequestTracker().SetupDataRequests(drm);
    }

    bool ExecuteHemorrhageProtocol()
    {
        const double V0_mL = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);

        m_Pulse->GetLogger()->Info("Initial blood volume: " + std::to_string(V0_mL) + " mL");
        
        // Record when hemorrhage begins
        m_HemorrhageStartTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
        
        // Log baseline (before hemorrhage starts)
        LogCriticalTimepoint("BASELINE - Before Hemorrhage");

        // Phase 1
        if (m_Scenario.phase1_pct > 0.0) {
            if (!RunHemorrhagePhase("Phase1", m_Scenario.phase1_pct,
                m_Scenario.phase1_min, V0_mL)) {
                return false;
            }
            
            // Log transition point (end of Phase1, before Phase2)
            LogCriticalTimepoint("TRANSITION - End of Fast Bleed, Start of Slow Bleed");

            // Stabilization gap
            if (m_Scenario.stabilize_gap_s > 0.0) {
                m_Pulse->GetLogger()->Info("Stabilization gap...");
                StopHemorrhage();
                if (!AdvanceAndTrackTime_s(m_Scenario.stabilize_gap_s)) {
                    return false;
                }
            }
        }

        // Phase 2
        if (m_Scenario.phase2_pct > 0.0) {
            if (!RunHemorrhagePhase("Phase2", m_Scenario.phase2_pct,
                m_Scenario.phase2_min, V0_mL)) {
                return false;
            }
        }

        // Stop final hemorrhage
        StopHemorrhage();
        
        // Log end of hemorrhage
        LogCriticalTimepoint("END OF HEMORRHAGE - Total 40% Blood Loss Complete");
        
        m_Pulse->GetLogger()->Info("Hemorrhage protocol complete");

        return true;
    }

    bool RunHemorrhagePhase(const char* phase_label, double loss_pct,
        double duration_min, double V0_mL)
    {
        std::stringstream ss;
        ss << "[" << phase_label << "] Starting " << (loss_pct * 100)
            << "% loss over " << duration_min << " min";
        m_Pulse->GetLogger()->Info(ss.str());
        m_Status.Info(ss.str());  // Also log to console

        // Calculate hemorrhage parameters based on CURRENT volume
        const double current_volume_start = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double amount_to_lose_mL = loss_pct * V0_mL;  // Lose X% of INITIAL volume
        const double target_mL = current_volume_start - amount_to_lose_mL;  // Target = current - amount to lose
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
        double current_volume = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        int step_count = 0;

        while (current_volume > target_mL) {
            if (!AdvanceAndTrackTime_s(InjuryTestConfig::SIMULATION_STEP_S)) {
                return false;
            }

            current_volume = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);

            // Log every minute (every 2 steps at 30s intervals)
            if (step_count % 2 == 0) {
                const double sim_time_s = m_Pulse->GetSimulationTime(TimeUnit::s);
                const double hem_time_min = (sim_time_s - m_HemorrhageStartTime_s) / 60.0;
                const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
                const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
                const double co = m_Pulse->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min);
                
                ss.str(""); ss.clear();
                ss << "[t=" << std::fixed << std::setprecision(1) << std::setw(4) << hem_time_min << " min] "
                   << "[" << phase_label << "] "
                   << "BV: " << std::setw(6) << std::setprecision(1) << current_volume << " mL | "
                   << "MAP: " << std::setw(4) << std::setprecision(1) << map << " mmHg | "
                   << "HR: " << std::setw(5) << std::setprecision(1) << hr << " bpm | "
                   << "CO: " << std::setw(4) << std::setprecision(1) << co << " L/min";
                m_Pulse->GetLogger()->Info(ss.str());
                m_Status.Info(ss.str());  // Also log to console
            }
            step_count++;

            // Check for patient collapse during hemorrhage
            if (m_StopRequested) {
                m_DeathTime_s = m_Pulse->GetSimulationTime(TimeUnit::s);
                m_Pulse->GetLogger()->Warning("Patient collapsed during " + std::string(phase_label));
                return true; // Return true to allow final logging
            }
        }

        ss.str(""); ss.clear();
        ss << "[" << phase_label << "] Complete. Current BV: " << current_volume << " mL";
        m_Pulse->GetLogger()->Info(ss.str());

        return true;
    }

    bool MonitorUntilDeath()
    {
        m_Pulse->GetLogger()->Info("Monitoring patient (no resuscitation)...");
        m_Status.Info("Monitoring patient until death or max time (no resuscitation)...");

        double elapsed_s = 0.0;
        int log_interval_steps = 4; // Log every 2 minutes (4 * 30s)
        int step_count = 0;

        while (!m_StopRequested && elapsed_s < InjuryTestConfig::MAX_SIMULATION_TIME_S) {
            if (!AdvanceAndTrackTime_s(InjuryTestConfig::SIMULATION_STEP_S)) {
                return false;
            }

            elapsed_s += InjuryTestConfig::SIMULATION_STEP_S;
            step_count++;

            // Periodic status logging
            if (step_count % log_interval_steps == 0) {
                LogCurrentStatus(elapsed_s);
            }

            // Check for death/collapse
            if (m_StopRequested) {
                m_DeathTime_s = elapsed_s;
                break;
            }

            // Manual death criteria checks
            const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
            const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);

            if (map < 20.0 || hr < 20.0) {
                m_DeathReason = "Severe Hypotension/Bradycardia";
                m_DeathTime_s = elapsed_s;
                m_StopRequested = true;
                break;
            }
        }

        if (elapsed_s >= InjuryTestConfig::MAX_SIMULATION_TIME_S) {
            m_Pulse->GetLogger()->Warning("Max simulation time reached - patient survived");
            m_DeathReason = "Survived (max time)";
            m_DeathTime_s = elapsed_s;
        }

        return true;
    }

    void LogCurrentStatus(double elapsed_s)
    {
        std::stringstream ss;
        const double sim_time_s = m_Pulse->GetSimulationTime(TimeUnit::s);
        const double hem_time_min = (sim_time_s - m_HemorrhageStartTime_s) / 60.0;
        const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
        const double bv = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double co = m_Pulse->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min);

        ss << "[t=" << std::fixed << std::setprecision(1) << std::setw(4) << hem_time_min << " min] "
            << "BV: " << std::setw(6) << std::setprecision(1) << bv << " mL | "
            << "MAP: " << std::setw(4) << std::setprecision(1) << map << " mmHg | "
            << "HR: " << std::setw(5) << std::setprecision(1) << hr << " bpm | "
            << "CO: " << std::setw(4) << std::setprecision(1) << co << " L/min";
        
        m_Pulse->GetLogger()->Info(ss.str());
        m_Status.Info(ss.str());  // Also log to console
    }
    
    void LogCriticalTimepoint(const std::string& label)
    {
        std::stringstream ss;
        const double sim_time_s = m_Pulse->GetSimulationTime(TimeUnit::s);
        const double hem_time_min = (sim_time_s - m_HemorrhageStartTime_s) / 60.0;
        
        const double map = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
        const double hr = m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
        const double bv = m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
        const double co = m_Pulse->GetCardiovascularSystem()->GetCardiacOutput(VolumePerTimeUnit::L_Per_min);

        ss << "\n*** " << label << " ***\n"
            << "    Time:  " << std::fixed << std::setprecision(1) << hem_time_min << " min\n"
            << "    BV:    " << std::setw(6) << std::setprecision(1) << bv << " mL\n"
            << "    MAP:   " << std::setw(4) << std::setprecision(1) << map << " mmHg\n"
            << "    HR:    " << std::setw(5) << std::setprecision(1) << hr << " bpm\n"
            << "    CO:    " << std::setw(4) << std::setprecision(1) << co << " L/min";
        
        m_Pulse->GetLogger()->Info(ss.str());
        m_Status.Info(ss.str());  // Also log to console
    }

    void LogFinalStatus()
    {
        std::stringstream ss;
        const double hem_time_min = (m_DeathTime_s - m_HemorrhageStartTime_s) / 60.0;
        
        ss << "\n=== FINAL STATUS ===" << "\n"
            << "Scenario: " << m_Scenario.label << "\n"
            << "Death Reason: " << m_DeathReason << "\n"
            << "Time Since Hemorrhage: " << std::fixed << std::setprecision(2) << hem_time_min << " min\n"
            << "Total Blood Loss: " << ((m_Scenario.phase1_pct + m_Scenario.phase2_pct) * 100) << "%\n"
            << "Final MAP: " << m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg) << " mmHg\n"
            << "Final HR: " << m_Pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min) << " bpm\n"
            << "Final BV: " << m_Pulse->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL) << " mL\n"
            << "==================";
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

    InjuryTestConfig::HemorrhageScenario m_Scenario;
    std::string m_OutputDir;
    std::string m_PatientStateFile;
    std::string m_DeathReason = "Unknown";
    double m_DeathTime_s = 0.0;
    double m_HemorrhageStartTime_s = 0.0;  // Track when hemorrhage actually begins
};

//==================================================================================================
// Main Entry Point
//==================================================================================================
int main(int argc, char* argv[])
{
    using namespace InjuryTestConfig;

    // Parse command-line arguments
    std::string patientStateFile = DEFAULT_PATIENT_STATE;
    
    if (argc > 1) {
        for (int i = 1; i < argc; i++) {
            std::string arg = argv[i];
            
            if (arg == "--help" || arg == "-h") {
                std::cout << "Usage: HemorrhageValidationDriver [OPTIONS]" << std::endl;
                std::cout << "Options:" << std::endl;
                std::cout << "  --patient-state <file>  Patient state file to use (default: " << DEFAULT_PATIENT_STATE << ")" << std::endl;
                std::cout << "  --help, -h              Show this help message" << std::endl;
                std::cout << std::endl;
                std::cout << "Example:" << std::endl;
                std::cout << "  HemorrhageValidationDriver --patient-state states/validation_profiles/Group1_NoResus@0s.json" << std::endl;
                return 0;
            }
            else if (arg == "--patient-state" && i + 1 < argc) {
                patientStateFile = argv[++i];
            }
            else {
                std::cerr << "Unknown argument: " << arg << std::endl;
                std::cerr << "Use --help for usage information" << std::endl;
                return 1;
            }
        }
    }

    // Resolve the patient state file path (makes it work from anywhere)
    std::string resolvedPath = ResolvePulseDataPath(patientStateFile);
    
    // Verify the file exists
    if (!std::filesystem::exists(resolvedPath)) {
        std::cerr << "ERROR: Patient state file not found!" << std::endl;
        std::cerr << "  Looking for: " << patientStateFile << std::endl;
        std::cerr << "  Resolved to: " << resolvedPath << std::endl;
        std::cerr << "  Current working directory: " << std::filesystem::current_path() << std::endl;
        return 1;
    }

    // Create output directory
    if (!CreatePath(OUTPUT_DIR)) {
        std::cerr << "Unable to create output directory: " << OUTPUT_DIR << std::endl;
        return 1;
    }

    PulseEngineThreadController ctrl(std::string(OUTPUT_DIR) + "/InjuryTesting.log");
    ctrl.GetLogger()->LogToConsole(true);

    ctrl.GetLogger()->Info("=================================================");
    ctrl.GetLogger()->Info("HEMORRHAGE VALIDATION - NO RESUSCITATION");
    ctrl.GetLogger()->Info("Patient state: " + resolvedPath);
    ctrl.GetLogger()->Info("Testing " + std::to_string(SCENARIOS.size()) + " scenario(s)");
    ctrl.GetLogger()->Info("=================================================");

    // Create simulations with resolved path
    std::vector<PulseEngineThreadController::Simulation*> sims;
    for (const auto& scenario : SCENARIOS) {
        sims.push_back(new HemorrhageTestSimulation(scenario, OUTPUT_DIR, resolvedPath, *ctrl.GetLogger()));
    }

    // Run all simulations
    ctrl.GetLogger()->Info("Starting simulations...");
    ctrl.Run(sims);
    ctrl.GetLogger()->Info("All simulations complete.");

    // Summary
    ctrl.GetLogger()->Info("\n=== SUMMARY ===");
    ctrl.GetLogger()->Info("Output directory: " + std::string(OUTPUT_DIR));
    ctrl.GetLogger()->Info("CSV files: InjuryTest_*.csv");
    ctrl.GetLogger()->Info("Log files: InjuryTest_*.log");

    return 0;
}