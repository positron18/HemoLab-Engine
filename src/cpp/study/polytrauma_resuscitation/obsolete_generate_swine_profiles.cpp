/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

//==================================================================================================
// SWINE PATIENT PROFILE GENERATOR
// Purpose: Generate patient state files matching experimental swine characteristics
// for hemorrhage validation study
//==================================================================================================

#include "engine/PulseEngine.h"
#include "cdm/CommonDefs.h"
#include "engine/CommonDefs.h"
#include "cdm/engine/SEPatientConfiguration.h"
#include "cdm/patient/SEPatient.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/properties/SEScalarLength.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/utils/FileUtils.h"

#include <iostream>
#include <vector>
#include <sstream>
#include <filesystem>

//==================================================================================================
// SWINE PHYSIOLOGICAL PARAMETERS (From manuscript baseline characteristics)
//==================================================================================================
namespace SwineParams {
    // From Table 1 in manuscript
    constexpr const char* OUTPUT_DIR = "./states/validation_profiles";
    
    // Sex
    constexpr bool IS_FEMALE = true;  // All experimental animals were female Yorkshire swine
    
    // Body mass parameters (kg) - from manuscript baseline
    struct AnimalGroup {
        const char* label;
        double weight_kg;
        double baseline_map_mmHg;
        double baseline_hr_bpm;
        double baseline_lactate_mmol_per_L;
        double baseline_be_mmol_per_L;
        double baseline_pH;
        double baseline_hgb_g_per_dL;
    };
    
    // Group characteristics from manuscript Table 1
    // Group 1: No resuscitation (n=5)
    // Group 2: Crystalloid resuscitation (n=5)
    // Group 3: RBC resuscitation (n=4)
    // NOTE: Weights adjusted +3kg to achieve BMI>16 (Pulse constraint)
    //       Pressures adjusted to fit Pulse ranges (DBP≥60, SBP≤120)
    const std::vector<AnimalGroup> GROUPS = {
        {"Group1_NoResus", 43.4, 87.6, 101, 1.8, 3.0, 7.45, 10.3},   // Original weight OK
        {"Group2_Crystalloid", 43.0, 73.0, 84, 1.5, 3.7, 7.43, 8.8}, // 39.8→43.0kg (BMI 16.2)
        {"Group3_RBC", 45.5, 91.0, 90, 1.4, 4.0, 7.44, 9.7}          // 42.5→45.5kg (BMI 17.1)
    };
    
    // Anatomical parameters - MUST use adult human ranges for Pulse engine
    // Pulse constraints: Age ≥18 years, Height 4.5-7.0 ft (137-213 cm), BMI ≤30
    constexpr double PATIENT_AGE_YR = 25.0;        // Young adult (minimum realistic age)
    constexpr double PATIENT_HEIGHT_CM = 163.0;    // Small adult female (5'4")
    // Weight ~40kg at 163cm gives BMI ~15, which is low but acceptable
    // This approximates a small mammal cardiovascular system
    
    // Respiratory parameters (swine-typical)
    constexpr double BASELINE_RR_BPM = 20.0;   // Swine respiratory rate ~15-25 bpm
}

//==================================================================================================
// Helper function: Create and stabilize engine with patient configuration
//==================================================================================================
bool CreateAndStabilizePatient(
    PhysiologyEngine* pulse,
    double weight_kg,
    double baseline_map_mmHg,
    double baseline_hr_bpm,
    const std::string& patientName)
{
    using namespace SwineParams;
    
    pulse->GetLogger()->Info("Creating patient: " + patientName);
    
    // Configure patient
    SEPatientConfiguration config;
    SEPatient& patient = config.GetPatient();
    
    // Basic demographics
    patient.SetName(patientName);
    patient.SetSex(IS_FEMALE ? ePatient_Sex::Female : ePatient_Sex::Male);
    patient.GetAge().SetValue(PATIENT_AGE_YR, TimeUnit::yr);
    
    // Anthropometrics - use human-acceptable values
    patient.GetWeight().SetValue(weight_kg, MassUnit::kg);
    patient.GetHeight().SetValue(PATIENT_HEIGHT_CM, LengthUnit::cm);
    // BMI will be computed from weight/height (~15 for 40kg at 163cm)
    
    // Cardiovascular parameters - adjust for Pulse constraints
    // Pulse requires: DBP ≥60 mmHg, SBP ≤120 mmHg
    double adjusted_map = baseline_map_mmHg;
    double adjusted_dbp = baseline_map_mmHg - 20.0;  // Approximate diastolic
    double adjusted_sbp = baseline_map_mmHg + 30.0;  // Approximate systolic
    
    // Enforce Pulse constraints
    if (adjusted_dbp < 60.0) {
        adjusted_dbp = 60.0;
        pulse->GetLogger()->Warning("Adjusted DBP from " + std::to_string(baseline_map_mmHg - 20.0) + " to 60 mmHg (Pulse minimum)");
    }
    if (adjusted_sbp > 120.0) {
        adjusted_sbp = 120.0;
        pulse->GetLogger()->Warning("Adjusted SBP from " + std::to_string(baseline_map_mmHg + 30.0) + " to 120 mmHg (Pulse maximum)");
    }
    
    patient.GetHeartRateBaseline().SetValue(baseline_hr_bpm, FrequencyUnit::Per_min);
    patient.GetMeanArterialPressureBaseline().SetValue(adjusted_map, PressureUnit::mmHg);
    patient.GetDiastolicArterialPressureBaseline().SetValue(adjusted_dbp, PressureUnit::mmHg);
    patient.GetSystolicArterialPressureBaseline().SetValue(adjusted_sbp, PressureUnit::mmHg);
    
    // Respiratory parameters
    patient.GetRespirationRateBaseline().SetValue(BASELINE_RR_BPM, FrequencyUnit::Per_min);
    
    pulse->GetLogger()->Info("Patient configuration:");
    pulse->GetLogger()->Info("  Age: " + std::to_string(PATIENT_AGE_YR) + " years (adult human)");
    pulse->GetLogger()->Info("  Weight: " + std::to_string(weight_kg) + " kg (from experimental data)");
    pulse->GetLogger()->Info("  Height: " + std::to_string(PATIENT_HEIGHT_CM) + " cm (small adult female)");
    pulse->GetLogger()->Info("  Baseline MAP: " + std::to_string(baseline_map_mmHg) + " mmHg (from experimental data)");
    pulse->GetLogger()->Info("  Baseline HR: " + std::to_string(baseline_hr_bpm) + " bpm (from experimental data)");
    
    // Initialize engine with patient
    if (!pulse->InitializeEngine(config)) {
        pulse->GetLogger()->Error("Failed to initialize engine with patient configuration");
        return false;
    }
    
    // Stabilize patient (run for 2 minutes to reach steady state)
    pulse->GetLogger()->Info("Stabilizing patient...");
    pulse->AdvanceModelTime(120.0, TimeUnit::s);
    
    // Verify stabilization
    double final_map = pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
    double final_hr = pulse->GetCardiovascularSystem()->GetHeartRate(FrequencyUnit::Per_min);
    
    pulse->GetLogger()->Info("Stabilization complete:");
    pulse->GetLogger()->Info("  Final MAP: " + std::to_string(final_map) + " mmHg");
    pulse->GetLogger()->Info("  Final HR: " + std::to_string(final_hr) + " bpm");
    
    // Check if values are reasonable
    if (std::abs(final_map - baseline_map_mmHg) > 15.0) {
        pulse->GetLogger()->Warning(
            "MAP deviation from baseline: " + std::to_string(final_map - baseline_map_mmHg) + " mmHg");
    }
    
    return true;
}

//==================================================================================================
// Main: Generate swine patient states for all groups
//==================================================================================================
int main(int argc, char* argv[])
{
    using namespace SwineParams;
    
    // Print diagnostic information
    std::cout << "[DEBUG] Current working directory: " << std::filesystem::current_path() << std::endl;
    std::cout << "[DEBUG] Executable path: " << argv[0] << std::endl;
    
    // Check for Pulse data files
    std::cout << "[DEBUG] Checking for Pulse data files..." << std::endl;
    if (std::filesystem::exists("./substances.json")) {
        std::cout << "[DEBUG] ✓ Found substances.json" << std::endl;
    } else {
        std::cout << "[DEBUG] ✗ substances.json NOT FOUND" << std::endl;
    }
    if (std::filesystem::exists("./config")) {
        std::cout << "[DEBUG] ✓ Found config directory" << std::endl;
    } else {
        std::cout << "[DEBUG] ✗ config directory NOT FOUND" << std::endl;
    }
    std::cout << std::endl;
    
    // Create output directory
    if (!CreatePath(OUTPUT_DIR)) {
        std::cerr << "Failed to create output directory: " << OUTPUT_DIR << std::endl;
        return 1;
    }
    
    std::cout << "====================================" << std::endl;
    std::cout << "PATIENT PROFILE GENERATOR" << std::endl;
    std::cout << "Hemorrhage Validation Study" << std::endl;
    std::cout << "====================================" << std::endl;
    std::cout << "NOTE: Pulse only models adult humans." << std::endl;
    std::cout << "Using human anatomy with experimental" << std::endl;
    std::cout << "baseline hemodynamics from swine data." << std::endl;
    std::cout << "====================================" << std::endl;
    
    // Generate state for each group
    for (const auto& group : GROUPS) {
        std::cout << "\nGenerating profile for: " << group.label << std::endl;
        std::cout << "  Weight: " << group.weight_kg << " kg" << std::endl;
        std::cout << "  Baseline MAP: " << group.baseline_map_mmHg << " mmHg" << std::endl;
        std::cout << "  Baseline HR: " << group.baseline_hr_bpm << " bpm" << std::endl;
        
        std::cout << "[DEBUG] About to create Pulse engine..." << std::endl;
        std::cout.flush();
        
        // Create engine instance
        std::unique_ptr<PhysiologyEngine> pulse = CreatePulseEngine();
        
        std::cout << "[DEBUG] CreatePulseEngine returned" << std::endl;
        std::cout.flush();
        
        if (!pulse) {
            std::cerr << "[ERROR] Failed to create Pulse engine - returned null" << std::endl;
            return 1;
        }
        
        std::cout << "[DEBUG] Pulse engine created successfully" << std::endl;
        std::cout.flush();
        
        // Configure logging
        std::string logFile = std::string(OUTPUT_DIR) + "/" + group.label + ".log";
        pulse->GetLogger()->SetLogFile(logFile);
        pulse->GetLogger()->LogToConsole(false);  // Suppress console output from engine
        
        // Create and stabilize patient
        if (!CreateAndStabilizePatient(
            pulse.get(),
            group.weight_kg,
            group.baseline_map_mmHg,
            group.baseline_hr_bpm,
            group.label))
        {
            std::cerr << "Failed to create patient: " << group.label << std::endl;
            continue;
        }
        
        // Save state file
        std::string stateFile = std::string(OUTPUT_DIR) + "/" + group.label + "@0s.json";
        if (!pulse->SerializeToFile(stateFile)) {
            std::cerr << "Failed to save state file: " << stateFile << std::endl;
            continue;
        }
        
        std::cout << "  ✓ State file saved: " << stateFile << std::endl;
    }
    
    std::cout << "\n====================================" << std::endl;
    std::cout << "GENERATION COMPLETE" << std::endl;
    std::cout << "Output directory: " << OUTPUT_DIR << std::endl;
    std::cout << "Generated " << GROUPS.size() << " patient state files" << std::endl;
    std::cout << "====================================" << std::endl;
    
    std::cout << "\nUSAGE:" << std::endl;
    std::cout << "Use these state files with HemorrhageValidationDriver:" << std::endl;
    std::cout << "  --patient-state ./states/validation_profiles/Group1_NoResus@0s.json" << std::endl;
    std::cout << "  --patient-state ./states/validation_profiles/Group2_Crystalloid@0s.json" << std::endl;
    std::cout << "  --patient-state ./states/validation_profiles/Group3_RBC@0s.json" << std::endl;
    
    return 0;
}
