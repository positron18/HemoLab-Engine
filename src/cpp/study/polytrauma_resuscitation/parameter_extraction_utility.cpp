/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

//==================================================================================================
// PARAMETER EXTRACTION UTILITY
// Purpose: Document all cardiovascular parameters used by Pulse Engine
// Output: Structured parameter table for Methods section of validation manuscript
// Required for: Reproducibility and transparency
//==================================================================================================

#include "engine/PulseEngine.h"
#include "cdm/CommonDefs.h"
#include "engine/CommonDefs.h"
#include "cdm/patient/SEPatient.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/system/physiology/SERespiratorySystem.h"
#include "cdm/system/physiology/SEBloodChemistrySystem.h"
#include "cdm/system/physiology/SERenalSystem.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/properties/SEScalarLength.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarAmountPerVolume.h"
#include "cdm/utils/FileUtils.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <iostream>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>
#include <map>
#include <filesystem>

// Robust path resolution - works from anywhere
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
    
    // Strategy 3: Try known install location (hardcoded fallback)
    fs::path installBase("C:/A_ResearchLocal_Git/kitware-pulse-engine-build/install/bin");
    fs::path path3 = installBase / fs::path(relativePath);
    if (fs::exists(path3)) {
        return path3.string();
    }
    
    // If nothing works, return the original relative path
    return relativePath;
}

//==================================================================================================
// Parameter Record Structure
//==================================================================================================
struct ParameterRecord {
    std::string category;
    std::string name;
    std::string value;
    std::string unit;
    std::string source;
    
    std::string ToCSV() const {
        return category + "," + name + "," + value + "," + unit + "," + source;
    }
    
    std::string ToMarkdown() const {
        return "| " + category + " | " + name + " | " + value + " | " + unit + " | " + source + " |";
    }
};

//==================================================================================================
// Parameter Extractor Class
//==================================================================================================
class ParameterExtractor
{
public:
    ParameterExtractor(PhysiologyEngine* engine) : m_Engine(engine) {}
    
    void ExtractAllParameters()
    {
        ExtractPatientParameters();
        ExtractCardiovascularParameters();
        ExtractRespiratoryParameters();
        ExtractBloodChemistryParameters();
        ExtractTrackedParameters();
        ExtractRenalParameters();
    }
    
    void SaveToFile(const std::string& filename, bool markdown = false)
    {
        std::ofstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "Failed to open file: " << filename << std::endl;
            return;
        }
        
        if (markdown) {
            // Markdown table header
            file << "# Pulse Physiology Engine Parameters\n\n";
            file << "## Patient Configuration\n\n";
            file << "| Category | Parameter | Value | Unit | Source |\n";
            file << "|----------|-----------|-------|------|--------|\n";
        } else {
            // CSV header
            file << "Category,Parameter,Value,Unit,Source\n";
        }
        
        // Write all parameters
        for (const auto& param : m_Parameters) {
            if (markdown) {
                file << param.ToMarkdown() << "\n";
            } else {
                file << param.ToCSV() << "\n";
            }
        }
        
        file.close();
        std::cout << "Parameters saved to: " << filename << std::endl;
        std::cout << "Total parameters documented: " << m_Parameters.size() << std::endl;
    }
    
    void PrintSummary()
    {
        std::cout << "\n=== PARAMETER EXTRACTION SUMMARY ===\n";
        
        std::map<std::string, int> categoryCount;
        for (const auto& param : m_Parameters) {
            categoryCount[param.category]++;
        }
        
        for (const auto& entry : categoryCount) {
            std::cout << entry.first << ": " << entry.second << " parameters\n";
        }
        
        std::cout << "Total: " << m_Parameters.size() << " parameters\n";
        std::cout << "====================================\n";
    }

private:
    void AddParameter(const std::string& category, const std::string& name, 
                     double value, const std::string& unit, const std::string& source = "Pulse Engine")
    {
        ParameterRecord record;
        record.category = category;
        record.name = name;
        
        std::stringstream ss;
        ss << std::fixed << std::setprecision(2) << value;
        record.value = ss.str();
        
        record.unit = unit;
        record.source = source;
        
        m_Parameters.push_back(record);
    }
    
    void AddParameter(const std::string& category, const std::string& name,
                     const std::string& value, const std::string& unit, const std::string& source = "Pulse Engine")
    {
        ParameterRecord record;
        record.category = category;
        record.name = name;
        record.value = value;
        record.unit = unit;
        record.source = source;
        
        m_Parameters.push_back(record);
    }
    
    void ExtractPatientParameters()
    {
        const SEPatient& patient = m_Engine->GetPatient();
        
        AddParameter("Patient", "Name", patient.GetName(), "-", "Configuration");
        AddParameter("Patient", "Sex", patient.GetSex() == ePatient_Sex::Male ? "Male" : "Female", "-", "Configuration");
        AddParameter("Patient", "Age", patient.GetAge(TimeUnit::yr), "years", "Configuration");
        AddParameter("Patient", "Weight", patient.GetWeight(MassUnit::kg), "kg", "Configuration");
        AddParameter("Patient", "Height", patient.GetHeight(LengthUnit::cm), "cm", "Configuration");
        
        // Note: Some optional parameters may not be accessible via direct getValue
        // if (patient.HasBodyFatFraction()) {
        //     AddParameter("Patient", "Body Fat Fraction", patient.GetBodyFatFraction(Scalar0To1Unit::unitless), "fraction", "Configuration");
        // }
        
        if (patient.HasHeartRateBaseline()) {
            AddParameter("Patient", "Heart Rate Baseline", patient.GetHeartRateBaseline(FrequencyUnit::Per_min), "bpm", "Configuration");
        }
        
        if (patient.HasMeanArterialPressureBaseline()) {
            AddParameter("Patient", "MAP Baseline", patient.GetMeanArterialPressureBaseline(PressureUnit::mmHg), "mmHg", "Configuration");
        }
        
        if (patient.HasDiastolicArterialPressureBaseline()) {
            AddParameter("Patient", "DBP Baseline", patient.GetDiastolicArterialPressureBaseline(PressureUnit::mmHg), "mmHg", "Configuration");
        }
        
        if (patient.HasSystolicArterialPressureBaseline()) {
            AddParameter("Patient", "SBP Baseline", patient.GetSystolicArterialPressureBaseline(PressureUnit::mmHg), "mmHg", "Configuration");
        }
        
        if (patient.HasRespirationRateBaseline()) {
            AddParameter("Patient", "Respiration Rate Baseline", patient.GetRespirationRateBaseline(FrequencyUnit::Per_min), "breaths/min", "Configuration");
        }
    }
    
    void ExtractCardiovascularParameters()
    {
        auto cv = m_Engine->GetCardiovascularSystem();
        
        // Hemodynamic parameters
        AddParameter("Cardiovascular", "Heart Rate", cv->GetHeartRate(FrequencyUnit::Per_min), "bpm", "Computed");
        // AddParameter("Cardiovascular", "Stroke Volume", cv->GetStrokeVolume(VolumeUnit::mL), "mL", "Computed");
        AddParameter("Cardiovascular", "Cardiac Output", cv->GetCardiacOutput(VolumePerTimeUnit::L_Per_min), "L/min", "Computed");
        // AddParameter("Cardiovascular", "Cardiac Index", cv->GetCardiacIndex(VolumePerTimeUnit::L_Per_min), "L/min", "Computed");
        
        // Pressures
        AddParameter("Cardiovascular", "Mean Arterial Pressure", cv->GetMeanArterialPressure(PressureUnit::mmHg), "mmHg", "Computed");
        AddParameter("Cardiovascular", "Systolic Arterial Pressure", cv->GetSystolicArterialPressure(PressureUnit::mmHg), "mmHg", "Computed");
        AddParameter("Cardiovascular", "Diastolic Arterial Pressure", cv->GetDiastolicArterialPressure(PressureUnit::mmHg), "mmHg", "Computed");
        AddParameter("Cardiovascular", "Pulse Pressure", cv->GetPulsePressure(PressureUnit::mmHg), "mmHg", "Computed");
        AddParameter("Cardiovascular", "Central Venous Pressure", cv->GetCentralVenousPressure(PressureUnit::mmHg), "mmHg", "Computed");
        AddParameter("Cardiovascular", "Mean Central Venous Pressure", cv->GetMeanCentralVenousPressure(PressureUnit::mmHg), "mmHg", "Computed");
        
        // Pulmonary circulation
        AddParameter("Cardiovascular", "Pulmonary Arterial Pressure", cv->GetPulmonaryArterialPressure(PressureUnit::mmHg), "mmHg", "Computed");
        // AddParameter("Cardiovascular", "Mean Pulmonary Arterial Pressure", cv->GetMeanPulmonaryArterialPressure(PressureUnit::mmHg), "mmHg", "Computed");
        AddParameter("Cardiovascular", "Pulmonary Capillary Wedge Pressure", cv->GetPulmonaryCapillariesWedgePressure(PressureUnit::mmHg), "mmHg", "Computed");
        
        // Volumes
        AddParameter("Cardiovascular", "Blood Volume", cv->GetBloodVolume(VolumeUnit::mL), "mL", "Computed");
        
        // Resistances - Note: Direct resistance accessors may not be available in all Pulse versions
        // AddParameter("Cardiovascular", "Systemic Vascular Resistance", cv->GetSystemicVascularResistance(FlowResistanceUnit::mmHg_s_Per_mL), "mmHg·s/mL", "Computed");
        // AddParameter("Cardiovascular", "Pulmonary Vascular Resistance", cv->GetPulmonaryVascularResistance(FlowResistanceUnit::mmHg_s_Per_mL), "mmHg·s/mL", "Computed");
        
        // Heart rhythm - May not be available in all Pulse versions
        // if (cv->HasHeartRhythm()) {
        //     AddParameter("Cardiovascular", "Heart Rhythm", eHeartRhythm_Name(cv->GetHeartRhythm()), "-", "Computed");
        // }
        
        // Ejection fraction - may not be accessible
        // if (cv->HasHeartEjectionFraction()) {
        //     AddParameter("Cardiovascular", "Heart Ejection Fraction", cv->GetHeartEjectionFraction().GetValue(), "fraction", "Computed");
        // }
    }
    
    void ExtractRespiratoryParameters()
    {
        auto resp = m_Engine->GetRespiratorySystem();
        
        // Ventilation
        AddParameter("Respiratory", "Respiration Rate", resp->GetRespirationRate(FrequencyUnit::Per_min), "breaths/min", "Computed");
        AddParameter("Respiratory", "Tidal Volume", resp->GetTidalVolume(VolumeUnit::mL), "mL", "Computed");
        AddParameter("Respiratory", "Total Lung Volume", resp->GetTotalLungVolume(VolumeUnit::L), "L", "Computed");
        
        // Gas exchange
        // Note: OxygenSaturation may not be directly available from respiratory system
        // if (resp->HasOxygenSaturation()) {
        //     AddParameter("Respiratory", "Oxygen Saturation", resp->GetOxygenSaturation().GetValue(), "fraction", "Computed");
        // }
        
        // End tidal CO2 - may not be accessible
        // if (resp->HasEndTidalCarbonDioxideFraction()) {
        //     AddParameter("Respiratory", "End Tidal CO2 Fraction", resp->GetEndTidalCarbonDioxideFraction().GetValue(), "fraction", "Computed");
        // }
    }
    
    void ExtractBloodChemistryParameters()
    {
        auto bc = m_Engine->GetBloodChemistrySystem();
        
        // Blood gases
        AddParameter("Blood Chemistry", "Arterial Oxygen Pressure", bc->GetArterialOxygenPressure(PressureUnit::mmHg), "mmHg", "Computed");
        AddParameter("Blood Chemistry", "Arterial Carbon Dioxide Pressure", bc->GetArterialCarbonDioxidePressure(PressureUnit::mmHg), "mmHg", "Computed");
        
        // pH - returns double directly
        AddParameter("Blood Chemistry", "Blood pH", bc->GetBloodPH(), "-", "Computed");
        
        // Hemoglobin
        AddParameter("Blood Chemistry", "Hemoglobin Content", bc->GetHemoglobinContent(MassUnit::g), "g", "Computed");
        
        // Oxygen saturation - returns double directly
        AddParameter("Blood Chemistry", "Oxygen Saturation", bc->GetOxygenSaturation(), "fraction", "Computed");
    }
    
    void ExtractTrackedParameters()
    {
        // These parameters are tracked during simulation via data requests but are not
        // directly accessible as baseline values. They are documented here for completeness.
        
        // Note: In actual simulations, the following are tracked:
        AddParameter("Tracked (Simulation)", "Base Excess", "N/A", "mEq/L", "Tracked during hemorrhage");
        AddParameter("Tracked (Simulation)", "Potassium (Aorta)", "N/A", "mmol/L", "Tracked during hemorrhage");
        AddParameter("Tracked (Simulation)", "Sodium (Aorta)", "N/A", "mmol/L", "Tracked during hemorrhage");
        AddParameter("Tracked (Simulation)", "Calcium (Aorta)", "N/A", "mmol/L", "Tracked during hemorrhage");
        AddParameter("Tracked (Simulation)", "Chloride (Aorta)", "N/A", "mmol/L", "Tracked during hemorrhage");
        AddParameter("Tracked (Simulation)", "Glucose (Aorta)", "N/A", "mmol/L", "Tracked during hemorrhage");
        AddParameter("Tracked (Simulation)", "Lactate (Aorta)", "N/A", "mmol/L", "Tracked during hemorrhage");
        AddParameter("Tracked (Simulation)", "Bicarbonate (Aorta)", "N/A", "mmol/L", "Tracked during hemorrhage");
    }
    
    void ExtractRenalParameters()
    {
        auto renal = m_Engine->GetRenalSystem();
        
        if (renal->HasUrineProductionRate()) {
            AddParameter("Renal", "Urine Production Rate", renal->GetUrineProductionRate(VolumePerTimeUnit::mL_Per_min), "mL/min", "Computed");
        }
        
        if (renal->HasGlomerularFiltrationRate()) {
            AddParameter("Renal", "Glomerular Filtration Rate", renal->GetGlomerularFiltrationRate(VolumePerTimeUnit::mL_Per_min), "mL/min", "Computed");
        }
    }

    PhysiologyEngine* m_Engine;
    std::vector<ParameterRecord> m_Parameters;
};

//==================================================================================================
// Main
//==================================================================================================
int main(int argc, char* argv[])
{
    std::string patientStateFile = "states/Soldier@0s.json";
    std::string outputFileCSV = "./ParameterExtraction.csv";
    std::string outputFileMD = "./ParameterExtraction.md";
    bool extractMarkdown = true;
    bool extractCSV = true;
    
    // Parse command line
    if (argc > 1) {
        for (int i = 1; i < argc; i++) {
            std::string arg = argv[i];
            
            if (arg == "--patient-state" && i + 1 < argc) {
                patientStateFile = argv[++i];
            }
            else if (arg == "--output-csv" && i + 1 < argc) {
                outputFileCSV = argv[++i];
            }
            else if (arg == "--output-md" && i + 1 < argc) {
                outputFileMD = argv[++i];
            }
            else if (arg == "--csv-only") {
                extractMarkdown = false;
            }
            else if (arg == "--md-only") {
                extractCSV = false;
            }
            else if (arg == "--help" || arg == "-h") {
                std::cout << "Usage: ParameterExtractionUtility [OPTIONS]\n"
                          << "Options:\n"
                          << "  --patient-state <file>  Patient state to load (default: states/Soldier@0s.json)\n"
                          << "  --output-csv <file>     CSV output filename (default: ./ParameterExtraction.csv)\n"
                          << "  --output-md <file>      Markdown output filename (default: ./ParameterExtraction.md)\n"
                          << "  --csv-only              Only generate CSV output\n"
                          << "  --md-only               Only generate Markdown output\n"
                          << "  --help, -h              Show this help\n\n"
                          << "Example:\n"
                          << "  ParameterExtractionUtility --patient-state states/StandardMale@0s.json\n";
                return 0;
            }
        }
    }
    
    // Resolve the patient state file path
    std::string resolvedPath = ResolvePulseDataPath(patientStateFile);
    
    // Verify the file exists
    if (!std::filesystem::exists(resolvedPath)) {
        std::cerr << "ERROR: Patient state file not found!" << std::endl;
        std::cerr << "  Looking for: " << patientStateFile << std::endl;
        std::cerr << "  Resolved to: " << resolvedPath << std::endl;
        std::cerr << "  Current working directory: " << std::filesystem::current_path() << std::endl;
        return 1;
    }
    
    std::cout << "====================================================\n";
    std::cout << "PULSE ENGINE PARAMETER EXTRACTION UTILITY\n";
    std::cout << "====================================================\n";
    std::cout << "Patient state: " << resolvedPath << "\n";
    std::cout << "Loading Pulse Engine...\n";
    
    // Create engine
    std::unique_ptr<PhysiologyEngine> pulse = CreatePulseEngine();
    if (!pulse) {
        std::cerr << "Failed to create Pulse engine\n";
        return 1;
    }
    
    pulse->GetLogger()->LogToConsole(false);
    
    // Load patient state
    std::cout << "Loading patient state...\n";
    if (!pulse->SerializeFromFile(resolvedPath)) {
        std::cerr << "Failed to load patient state: " << resolvedPath << "\n";
        return 1;
    }
    
    std::cout << "Patient loaded successfully.\n";
    std::cout << "Stabilizing engine (30 seconds)...\n";
    
    // Brief stabilization
    pulse->AdvanceModelTime(30.0, TimeUnit::s);
    
    std::cout << "Extracting parameters...\n";
    
    // Extract parameters
    ParameterExtractor extractor(pulse.get());
    extractor.ExtractAllParameters();
    
    // Print summary
    extractor.PrintSummary();
    
    // Save to files
    std::cout << "\nSaving parameter documentation...\n";
    
    if (extractCSV) {
        extractor.SaveToFile(outputFileCSV, false);
    }
    
    if (extractMarkdown) {
        extractor.SaveToFile(outputFileMD, true);
    }
    
    std::cout << "\n====================================================\n";
    std::cout << "PARAMETER EXTRACTION COMPLETE\n";
    std::cout << "====================================================\n";
    std::cout << "Use these files for the Methods section of your manuscript.\n";
    std::cout << "CSV format suitable for import into tables.\n";
    std::cout << "Markdown format ready for direct inclusion in documentation.\n";
    
    return 0;
}
