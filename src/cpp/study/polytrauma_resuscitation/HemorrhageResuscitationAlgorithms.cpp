/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
/* Developed in conjuction with Johns Hopkins University, ASPIRE Lab, Mingfeng Cao*/

#include <cstring>

#include "HemorrhageResuscitationAlgorithms.h"

#include "cdm/engine/SEDataRequestManager.h"
#include "cdm/engine/SEEngineTracker.h"
#include "cdm/engine/SEEventManager.h"
#include "cdm/engine/SEActionManager.h"
#include "cdm/engine/SEPatientActionCollection.h"
#include "cdm/compartment/SECompartmentManager.h"
#include "cdm/patient/SEPatient.h"
#include "cdm/patient/actions/SEHemorrhage.h"
#include "cdm/patient/actions/SESubstanceBolus.h"
#include "cdm/patient/actions/SESubstanceCompoundInfusion.h"
#include "cdm/patient/actions/SESubstanceInfusion.h"
#include "cdm/system/physiology/SEBloodChemistrySystem.h"
#include "cdm/system/physiology/SECardiovascularSystem.h"
#include "cdm/system/physiology/SEEnergySystem.h"
#include "cdm/system/physiology/SERespiratorySystem.h"
#include "cdm/substance/SESubstanceManager.h"
#include "cdm/substance/SESubstanceCompound.h"
#include "cdm/properties/SEScalar0To1.h"
#include "cdm/properties/SEScalarFrequency.h"
#include "cdm/properties/SEScalarMass.h"
#include "cdm/properties/SEScalarMassPerVolume.h"
#include "cdm/properties/SEScalarPressure.h"
#include "cdm/properties/SEScalarTemperature.h"
#include "cdm/properties/SEScalarTime.h"
#include "cdm/properties/SEScalarVolume.h"
#include "cdm/properties/SEScalarVolumePerTime.h"
#include "cdm/utils/FileUtils.h"

HemorrhageResuscitationAlgorithms::HemorrhageResuscitationAlgorithms(const std::string& patientState, const std::string& outDir, const Configuration& cfg, Logger& status) : PulseEngineThreadController::Simulation(status)
{
  m_PatientState = patientState;
  m_OutputDir = outDir;
  m_Config = cfg;

  std::stringstream oss;
  oss << "resus"
    << "_SA" << pulse::cdm::to_string(m_Config.saline_mL)
    << "_SD" << std::to_string(m_Config.saline_dur_s)
    << "_DG" << std::to_string(m_Config.drip_gap_s)
    << "_NEM" << pulse::cdm::to_string(m_Config.ne_max)
    << "_NES" << pulse::cdm::to_string(m_Config.ne_step)
    << "_HTHI" << std::to_string(m_Config.hyper_thr_mmHg)
    << "_HTLO" << std::to_string(m_Config.hypo_thr_mmHg);
  m_BaseName = oss.str();
}


//--------------------------------------------------------------------------------------------------
// State Assessment
//--------------------------------------------------------------------------------------------------
enum class MapMode { Emergency, Rescue, Hypotension, Normal, Hypertension };

struct MapThresholds {
  double emergency_hi = 30.0; // [0,30)
  double rescue_hi = 45.0; // [30,45)
  double hypotension_hi = 65.0; // [45,65)
  double normal_hi = 80.0; // [65,80)
};

// --- add hysteresis to prevent state flapping near boundaries ---
struct MapHysteresis {
  double emergency_rescue = 2.0; // mmHg gap to move up/down around each boundary
  double rescue_hypo = 2.0;
  double hypo_normal = 3.0;
  double normal_hyper = 3.0;
};

[[nodiscard]] inline constexpr std::string_view ToString(MapMode m) noexcept {
  switch (m) {
  case MapMode::Emergency:   return "Emergency";
  case MapMode::Rescue:      return "Rescue";
  case MapMode::Hypotension: return "Hypotension";
  case MapMode::Normal:      return "Normal";
  case MapMode::Hypertension:return "Hypertension";
  }
  return "Unknown";
}

// Stateless hysteresis classifier.
[[nodiscard]] inline MapMode ClassifyMAP_Hysteresis(double map_mmHg,
  MapMode prev,
  const MapThresholds& t = {},
  const MapHysteresis& h = {}) noexcept
{
  if (!std::isfinite(map_mmHg)) return MapMode::Emergency;
  const double m = map_mmHg < 0.0 ? 0.0 : map_mmHg;

#ifndef NDEBUG
  // Basic sanity so thresholds are strictly ascending.
  assert(t.emergency_hi < t.rescue_hi && t.rescue_hi < t.hypotension_hi &&
    t.hypotension_hi < t.normal_hi);
#endif

  switch (prev) {
  case MapMode::Emergency:
    if (m >= t.emergency_hi + h.emergency_rescue) return MapMode::Rescue;
    return MapMode::Emergency;

  case MapMode::Rescue:
    if (m < t.emergency_hi - h.emergency_rescue) return MapMode::Emergency;
    if (m >= t.rescue_hi + h.rescue_hypo)      return MapMode::Hypotension;
    return MapMode::Rescue;

  case MapMode::Hypotension:
    if (m < t.rescue_hi - h.rescue_hypo)    return MapMode::Rescue;
    if (m >= t.hypotension_hi + h.hypo_normal)    return MapMode::Normal;
    return MapMode::Hypotension;

  case MapMode::Normal:
    if (m < t.hypotension_hi - h.hypo_normal)    return MapMode::Hypotension;
    if (m >= t.normal_hi + h.normal_hyper)   return MapMode::Hypertension;
    return MapMode::Normal;

  case MapMode::Hypertension:
    if (m < t.normal_hi - h.normal_hyper)   return MapMode::Normal;
    return MapMode::Hypertension;
  }
  return prev;
}

// tiny state machine that tracks mode, detects changes, and accumulates dwell time.
struct MapModeTracker {
  MapThresholds thresholds{};
  MapHysteresis hyst{};
  MapMode mode{ MapMode::Normal };
  double dwell_s{ 0.0 };

  struct UpdateResult {
    MapMode mode;
    bool    changed;
    double  dwell_seconds; // dwell time of the *new* mode so far (resets on change)
  };

  [[nodiscard]] inline UpdateResult update(double map_mmHg, double dt_seconds) noexcept {
    const MapMode prev = mode;
    mode = ClassifyMAP_Hysteresis(map_mmHg, mode, thresholds, hyst);

    if (mode == prev) {
      dwell_s += (dt_seconds > 0.0 ? dt_seconds : 0.0);
      return { mode, false, dwell_s };
    }
    else {
      dwell_s = (dt_seconds > 0.0 ? dt_seconds : 0.0);
      return { mode, true, dwell_s };
    }
  }
};

// Map classification using runtime thresholds:
//   <=30 Emergency, <=45 Rescue, <=hypo_thr Hypotension, <=hyper_thr Normal, else Hypertension
inline MapMode ClassifyMAP_WithThresholds(double map_now_mmHg,
  double hypo_thr_mmHg,
  double hyper_thr_mmHg)
{
  if (map_now_mmHg <= 30.0)  return MapMode::Emergency;
  if (map_now_mmHg <= 45.0)  return MapMode::Rescue;
  if (map_now_mmHg <= hypo_thr_mmHg)  return MapMode::Hypotension;
  if (map_now_mmHg <= hyper_thr_mmHg) return MapMode::Normal;
  return MapMode::Hypertension;
}

//--------------------------------------------------------------------------------------------------
// Bolus Control
//--------------------------------------------------------------------------------------------------
//---------------- Internals ----------------
namespace detail {
  inline double rate_mL_per_hr(double total_mL, double duration_s) {
    // Utility that converts a bolus/volume over seconds to a mL/hour rate
    // mL/hr = total_mL / (duration_hr) = total_mL * 3600 / duration_s
    return total_mL * 3600.0 / duration_s;
  }

  inline void log_info(PhysiologyEngine& pe, const std::string& msg) {
    pe.GetLogger()->Info(msg);
  }
  inline void log_error(PhysiologyEngine& pe, const std::string& msg) {
    pe.GetLogger()->Error(msg);
  }
}

//---------------- Saline Bolus (via compound infusion) ---------------- 
[[nodiscard]] inline bool GiveSalineBolus(PhysiologyEngine& pe,
  const char* name_compound,
  double total_mL,
  double duration_s)
{
  if (!(total_mL > 0.0) || !(duration_s > 0.0)) {
    detail::log_error(pe, "GiveSalineBolus: total_mL and duration_s must be > 0.");
    return false;
  }

  const SESubstanceCompound* cmp = pe.GetSubstanceManager().GetCompound(name_compound);
  if (!cmp) {
    std::stringstream oss;
    oss << "GiveSalineBolus: compound not found: " << (name_compound ? name_compound : "(null)");
    detail::log_error(pe, oss.str());
    return false;
  }

  const double rate_mL_per_hr = detail::rate_mL_per_hr(total_mL, duration_s);

  SESubstanceCompoundInfusion inf(*cmp);
  inf.GetBagVolume().SetValue(total_mL, VolumeUnit::mL);
  inf.GetRate().SetValue(rate_mL_per_hr, VolumePerTimeUnit::mL_Per_hr);

  const bool ok = pe.ProcessAction(inf);
  if (!ok) {
    detail::log_error(pe, "[Bolus][Saline] ProcessAction failed.");
    return false;
  }

  std::stringstream oss;
  oss << "[Bolus][Saline] " << total_mL << " mL over " << duration_s << " s"
    << " | rate=" << rate_mL_per_hr << " mL/hr"
    << " | t=" << pe.GetSimulationTime(TimeUnit::s) << " s";
  detail::log_info(pe, oss.str());
  return true;
}

//// ---------------- Norepinephrine bolus ----------------
//[[nodiscard]] inline bool GiveNEBolus(PhysiologyEngine& pe,
//    const char* name_substance,
//    double conc_ug_per_mL,
//    double total_mL)
//{
//    if (!(conc_ug_per_mL > 0.0) || !(total_mL > 0.0)) {
//        detail::log_error(pe, "GiveNEBolus: conc_ug_per_mL and total_mL must be > 0.");
//        return false;
//    }
//
//    const SESubstance* sub = pe.GetSubstanceManager().GetSubstance(name_substance);
//    if (!sub) {
//        std::stringstream oss;
//        oss << "GiveNEBolus: substance not found: " << (name_substance ? name_substance : "(null)");
//        detail::log_error(pe, oss.str());
//        return false;
//    }
//
//    SESubstanceBolus bolus(*sub);
//    bolus.GetConcentration().SetValue(conc_ug_per_mL, MassPerVolumeUnit::ug_Per_mL);
//    bolus.GetDose().SetValue(total_mL, VolumeUnit::mL);
//    bolus.SetAdminRoute(eSubstanceAdministration_Route::Intravenous);
//
//    const bool ok = pe.ProcessAction(bolus);
//    if (!ok) {
//        detail::log_error(pe, "[Bolus][NE] ProcessAction failed.");
//        return false;
//    }
//
//    const double mass_ug = conc_ug_per_mL * total_mL;
//    std::stringstream oss;
//    oss << "[Bolus][NE] " << total_mL << " mL @ " << conc_ug_per_mL << " ug/mL"
//        << " | mass=" << mass_ug << " ug"
//        << " | t=" << pe.GetSimulationTime(TimeUnit::s) << " s";
//    detail::log_info(pe, oss.str());
//    return true;
//}

// ---------------- Whole blood bolus ----------------
static bool GiveBloodBolus(PhysiologyEngine& pe,
  const char* name_compound,  // e.g., "WholeBlood" or "Blood"
  double total_mL,
  double duration_s)
{
  if (total_mL <= 0.0 || duration_s <= 0.0) {
    pe.GetLogger()->Error("GiveBloodBolus: total_mL and duration_s must be > 0.");
    return false;
  }

  // Try requested name
  const SESubstanceCompound* cmp = pe.GetSubstanceManager().GetCompound(name_compound);
  if (!cmp && std::strcmp(name_compound, "WholeBlood") != 0)
    cmp = pe.GetSubstanceManager().GetCompound("WholeBlood");
  if (!cmp && std::strcmp(name_compound, "Blood") != 0)
    cmp = pe.GetSubstanceManager().GetCompound("Blood");

  if (!cmp) {
    pe.GetLogger()->Error(std::string("GiveBloodBolus: blood compound not found (tried: ") +
      name_compound + ", WholeBlood, Blood)");
    return false;
  }

  // mL/hr = total_mL / (duration_min)
  const double rate_mL_per_hr = total_mL / (duration_s / 60.0);

  SESubstanceCompoundInfusion inf(*cmp);
  inf.GetBagVolume().SetValue(total_mL, VolumeUnit::mL);
  inf.GetRate().SetValue(rate_mL_per_hr, VolumePerTimeUnit::mL_Per_hr);

  const bool ok = pe.ProcessAction(inf);
  if (ok) {
    pe.GetLogger()->Info(std::stringstream()
      << "[Bolus][Blood] " << total_mL << " mL over " << duration_s << " s"
      << " | rate=" << rate_mL_per_hr << " mL/hr"
      << " | t=" << pe.GetSimulationTime(TimeUnit::s) << " s");
  }
  else {
    pe.GetLogger()->Error("[Bolus][Blood] ProcessAction failed.");
  }
  return ok;
}

//// ---------- config/state for conditional boluses ----------
//struct SimpleBolusConfig {
//    // names to match SubstanceManager
//    const char* saline_name = "Saline";
//    const char* ne_name = "Norepinephrine";
//
//    // minimal time gap between any two bolus actions (seconds)
//    double min_gap_s = 300.0;
//
//    // saline recipes
//    double saline_emerg_mL = 1000.0;
//    double saline_emerg_duration_s = 120.0;   // fast push
//    double saline_rescue_mL = 500.0;
//    double saline_rescue_duration_s = 60.0;
//
//    // NE recipes (ug/mL * mL = ug)
//    double ne_conc_ug_per_mL = 100.0;
//    double ne_emerg_mL = 2.0;   // 200 ug
//    double ne_rescue_mL = 1.0;   // 100 ug
//};
//
//struct SimpleBolusState {
//    double last_action_s = -1e18;  // time of last successful bolus
//    double saline_accumulated_mL = 0.0; // running total saline (mL)
//};
//
//// ----- GiveConditionalBolus: define 5-arg BASE -----
//inline void GiveConditionalBolus(PhysiologyEngine& pe,
//    const SimpleBolusConfig& cfg,
//    SimpleBolusState& st,
//    MapMode mode,
//    double sim_s)
//{
//    if ((sim_s - st.last_action_s) <= cfg.min_gap_s) return;
//
//    double saline_mL = 0.0, saline_dur_s = 0.0, ne_mL = 0.0;
//    switch (mode) {
//    case MapMode::Emergency:
//        saline_mL = cfg.saline_emerg_mL;  saline_dur_s = cfg.saline_emerg_duration_s;  ne_mL = cfg.ne_emerg_mL;  break;
//    case MapMode::Rescue:
//        saline_mL = cfg.saline_rescue_mL; saline_dur_s = cfg.saline_rescue_duration_s; ne_mL = cfg.ne_rescue_mL; break;
//    default: return;
//    }
//
//    bool any_success = false;
//
//    if (saline_mL > 0.0 && saline_dur_s > 0.0) {
//        if (GiveSalineBolus(pe, cfg.saline_name, saline_mL, saline_dur_s)) {
//            any_success = true;
//            st.saline_accumulated_mL += saline_mL;
//            std::stringstream oss;
//            oss << "[Bolus][Saline][Total] accumulated=" << st.saline_accumulated_mL << " mL"
//                << " | t=" << sim_s << " s";
//            pe.GetLogger()->Info(oss.str());
//        }
//    }
//
//    //if (ne_mL > 0.0) {
//    //    if (GiveNEBolus(pe, cfg.ne_name, cfg.ne_conc_ug_per_mL, ne_mL)) {
//    //        any_success = true;
//    //    }
//    //}
//
//    if (any_success) {
//        st.last_action_s = pe.GetSimulationTime(TimeUnit::s);
//    }
//}
//
//// ----- GiveConditionalBolus: the 4-arg WRAPPER -----
//inline void GiveConditionalBolus(PhysiologyEngine& pe,
//    const SimpleBolusConfig& cfg,
//    SimpleBolusState& st,
//    MapMode mode)
//{
//    const double sim_s = pe.GetSimulationTime(TimeUnit::s);
//    GiveConditionalBolus(pe, cfg, st, mode, sim_s); // calls the base
//}

//--------------------------------------------------------------------------------------------------
// Drip Control  NE
//--------------------------------------------------------------------------------------------------
struct NE_DripParams {
  // Substance name
  const char* ne_name = "Norepinephrine";

  // Patient & bag
  double weight_kg = 70.0;                  // default value; should be set from input arguments
  double ne_bag_conc_mg_per_mL = 1.0;       // mg/mL (== 1000 mcg/mL)

  // Dose ladder
  double ne_max_mcg_per_kg_min = 3.0;       // safety cap

  // Step sizes
  double ne_step_up_mcg_per_kg_min = 0.02;
  double ne_step_down_mcg_per_kg_min = 0.02;

  // Cooldowns (seconds) for drip changes
  int cd_emergency_s = 30;
  int cd_rescue_s = 30;
  int cd_hypo_s = 30;
  int cd_hyper_s = 30;

  // Hypertension scheduler/threshold
  int    hyper_check_period_s = 120;      // cadence
  int    hyper_checks_needed = 3;        // consecutive positives
  double hyper_map_threshold_mmHg = 80.0;   // threshold
};

struct NE_DripState {
  // Substance and persistent infusion
  const SESubstance* NE = nullptr;
  std::unique_ptr<SESubstanceInfusion> neInf;

  // Commanded dose state
  double ne_mcg_per_kg_min = 0.0;

  // Drip gate (cooldown, in sim seconds)
  double gate_until_s = 0.0;

  // Hypertension scheduler/counter
  double next_hyper_check_s = 0.0;
  int    hyper_counter = 0;

  // Track current bag concentration to allow live updates
  double active_bag_conc_mg_per_mL = std::numeric_limits<double>::quiet_NaN();

  bool initialized = false;
};

namespace ne_detail {
  inline void log_info(PhysiologyEngine& pe, const std::string& s) { pe.GetLogger()->Info(s); }
  inline void log_error(PhysiologyEngine& pe, const std::string& s) { pe.GetLogger()->Error(s); }

  // dose (mcg/kg/min) -> pump rate (mL/hr)
  inline double DoseToRate_mL_per_hr(double dose_mcg_per_kg_min,
    double weight_kg,
    double bag_conc_mg_per_mL) {
    if (!(dose_mcg_per_kg_min > 0.0) || !(weight_kg > 0.0) || !(bag_conc_mg_per_mL > 0.0))
      return 0.0;
    const double mcg_per_min = dose_mcg_per_kg_min * weight_kg;   // mcg/min
    const double mcg_per_mL = bag_conc_mg_per_mL * 1000.0;       // mg/mL -> mcg/mL
    const double mL_per_min = mcg_per_min / mcg_per_mL;          // mL/min
    return mL_per_min * 60.0;                                     // mL/hr
  }

  inline int Cooldown_s(const NE_DripParams& p, MapMode mode) {
    switch (mode) {
    case MapMode::Emergency:    return p.cd_emergency_s;
    case MapMode::Rescue:       return p.cd_rescue_s;
    case MapMode::Hypotension:  return p.cd_hypo_s;
    case MapMode::Hypertension: return p.cd_hyper_s;
    default:                    return 0; // Normal: hold
    }
  }

  // Initial NE choice from current MAP (when NE==0)
  inline double InitialNE_FromMAP(double map_now_mmHg) {
    if (map_now_mmHg < 30.0) return 0.15;
    if (map_now_mmHg < 35.0) return 0.11;
    if (map_now_mmHg < 40.0) return 0.07;
    /* <=45 */                return 0.03; // includes [40,45]
  }

  // current pump rate (mL/hr) from current dose & bag concentration
  inline double CurrentNE_Rate_mL_per_hr(const NE_DripParams& p, const NE_DripState& st) {
    return DoseToRate_mL_per_hr(st.ne_mcg_per_kg_min, p.weight_kg, p.ne_bag_conc_mg_per_mL);
  }
}

// Ensure infusion exists
[[nodiscard]] inline bool EnsureNEReady(PhysiologyEngine& pe,
  const NE_DripParams& params,
  NE_DripState& st)
{
  if (!st.initialized) {
    st.NE = pe.GetSubstanceManager().GetSubstance(params.ne_name);
    if (!st.NE) {
      std::stringstream oss;
      oss << "[Drip] NE substance not found: " << (params.ne_name ? params.ne_name : "(null)");
      ne_detail::log_error(pe, oss.str());
      return false;
    }

    st.neInf = std::make_unique<SESubstanceInfusion>(*st.NE);
    st.neInf->GetConcentration().SetValue(params.ne_bag_conc_mg_per_mL, MassPerVolumeUnit::mg_Per_mL);
    st.neInf->GetRate().SetValue(0.0, VolumePerTimeUnit::mL_Per_hr);
    if (!pe.ProcessAction(*st.neInf)) {
      ne_detail::log_error(pe, "[Drip] NE ProcessAction init failed.");
      return false;
    }

    const double now_s = pe.GetSimulationTime(TimeUnit::s);
    st.gate_until_s = now_s; // open now
    st.next_hyper_check_s = now_s + static_cast<double>(params.hyper_check_period_s);
    st.hyper_counter = 0;
    st.active_bag_conc_mg_per_mL = params.ne_bag_conc_mg_per_mL;
    st.initialized = true;

    ne_detail::log_info(pe, "[Drip] NE initialized (rate = 0 mL/hr).");
    return true;
  }

  // Live update: if bag concentration changed, update infusion concentration and reapply current rate
  constexpr double EPS = 1e-9;
  if (std::fabs(params.ne_bag_conc_mg_per_mL - st.active_bag_conc_mg_per_mL) > EPS) {
    st.neInf->GetConcentration().SetValue(params.ne_bag_conc_mg_per_mL, MassPerVolumeUnit::mg_Per_mL);

    // Recalculate current rate for the SAME dose with new bag conc
    const double rate_mL_per_hr = ne_detail::DoseToRate_mL_per_hr(
      st.ne_mcg_per_kg_min, params.weight_kg, params.ne_bag_conc_mg_per_mL);

    st.neInf->GetRate().SetValue(rate_mL_per_hr, VolumePerTimeUnit::mL_Per_hr);
    if (!pe.ProcessAction(*st.neInf)) {
      ne_detail::log_error(pe, "[Drip] NE bag concentration update failed.");
      return false;
    }
    st.active_bag_conc_mg_per_mL = params.ne_bag_conc_mg_per_mL;

    std::stringstream oss;
    oss << "[Drip][NE] Bag concentration changed -> " << params.ne_bag_conc_mg_per_mL
      << " mg/mL; rate adjusted to " << rate_mL_per_hr << " mL/hr";
    ne_detail::log_info(pe, oss.str());
  }
  return true;
}

// Apply a new NE dose (mcg/kg/min) -> writes infusion rate (mL/hr) using *current input arguments*
[[nodiscard]] inline bool SetNE_Dose(PhysiologyEngine& pe,
  const NE_DripParams& params,
  NE_DripState& st,
  double new_dose_mcg_per_kg_min,
  double sim_s)
{
  if (!st.neInf) return false;

  const double clamped = std::clamp(new_dose_mcg_per_kg_min, 0.0, params.ne_max_mcg_per_kg_min);
  constexpr double EPS = 1e-6;
  if (std::fabs(clamped - st.ne_mcg_per_kg_min) < EPS) return true;

  const double rate_mL_per_hr =
    ne_detail::DoseToRate_mL_per_hr(clamped, params.weight_kg, params.ne_bag_conc_mg_per_mL);

  st.neInf->GetRate().SetValue(rate_mL_per_hr, VolumePerTimeUnit::mL_Per_hr);
  if (!pe.ProcessAction(*st.neInf)) return false;

  st.ne_mcg_per_kg_min = clamped;

  std::stringstream oss;
  oss << "[Drip][NE] SET " << st.ne_mcg_per_kg_min << " mcg/kg/min"
    << " -> " << rate_mL_per_hr << " mL/hr"
    << " @t=" << sim_s << " s";
  ne_detail::log_info(pe, oss.str());
  return true;
}

// ----- NE_DripStep: define 6-arg BASE ----
inline void NE_DripStep(PhysiologyEngine& pe,
  const NE_DripParams& params,
  NE_DripState& st,
  double map_now_mmHg,
  MapMode mode,
  double sim_s)
{
  if (!EnsureNEReady(pe, params, st)) return;

  // --- Hypertension scheduler ---
  if (sim_s >= st.next_hyper_check_s) {
    const bool above = (map_now_mmHg > params.hyper_map_threshold_mmHg);
    st.hyper_counter = above ? (st.hyper_counter + 1) : 0;

    const double overdue = sim_s - st.next_hyper_check_s;
    const int    n_periods = static_cast<int>(
      std::floor(overdue / static_cast<double>(params.hyper_check_period_s))) + 1;
    st.next_hyper_check_s += static_cast<double>(n_periods * params.hyper_check_period_s);
  }

  const bool gate_open = (sim_s >= st.gate_until_s);

  // --- Sustained hypertension step-down ---
  if (gate_open && st.hyper_counter >= params.hyper_checks_needed) {
    if (st.ne_mcg_per_kg_min > 0.0) {
      if (SetNE_Dose(pe, params, st,
        st.ne_mcg_per_kg_min - params.ne_step_down_mcg_per_kg_min,
        sim_s))
      {
        st.gate_until_s = sim_s + static_cast<double>(ne_detail::Cooldown_s(params, MapMode::Hypertension));
        st.hyper_counter = 0;
        return; // one change per step
      }
    }
  }

  // --- Normal MAP: hold ---
  if (mode == MapMode::Normal) return;

  // --- Low-pressure modes: Emergency / Rescue / Hypotension ---
  if (mode == MapMode::Emergency || mode == MapMode::Rescue || mode == MapMode::Hypotension) {
    if (!gate_open) return;

    if (st.ne_mcg_per_kg_min <= 1e-6) {
      // Initialize NE if currently off
      const double init_ne = ne_detail::InitialNE_FromMAP(map_now_mmHg);
      if (SetNE_Dose(pe, params, st, init_ne, sim_s)) {
        st.gate_until_s = sim_s + static_cast<double>(ne_detail::Cooldown_s(params, mode));
        return; // one change per step
      }
    }
    else {
      // Up-titration
      const double next_ne = st.ne_mcg_per_kg_min + params.ne_step_up_mcg_per_kg_min;
      if (SetNE_Dose(pe, params, st, next_ne, sim_s)) {
        st.gate_until_s = sim_s + static_cast<double>(ne_detail::Cooldown_s(params, mode));
        return; // one change per step
      }
    }
  }
}

// ----- NE_DripStep: 5-arg WRAPPER -----
inline void NE_DripStep(PhysiologyEngine& pe,
  const NE_DripParams& params,
  NE_DripState& st,
  double map_now_mmHg,
  MapMode mode)
{
  const double sim_s = pe.GetSimulationTime(TimeUnit::s);
  NE_DripStep(pe, params, st, map_now_mmHg, mode, sim_s);
}


//--------------------------------------------------------------------------------------------------
// Hemorrhage Definition
//--------------------------------------------------------------------------------------------------
bool HemorrhageResuscitationAlgorithms::CreateInitialHemorrhageState(
  Logger& log,
  const std::string& stateFilename,
  double phase1_pct, double phase1_min,
  double phase2_pct, double phase2_min,
  double step_s,
  double stabilize_s,
  double delay_s,
  const std::string& initialPatientState
)
{
  if (FileExists(stateFilename))
  {
    log.Info(stateFilename + " alread exists.");
    return true;
  }
  std::stringstream oss;

  // --- basic input normalization & checks ---
  auto normalize_pct = [](double p) {
    return (p > 1.0) ? (p * 0.01) : p; // allow 20 -> 0.20
    };
  phase1_pct = std::max(0.0, normalize_pct(phase1_pct));
  phase2_pct = std::max(0.0, normalize_pct(phase2_pct));

  if (phase1_pct + phase2_pct >= 0.60) {
    log.Error("Total planned hemorrhage >=60% of V0; refusing to run.");
    return false;
  }

  if (step_s <= 0.0 || phase1_min <= 0.0 || phase2_min <= 0.0) {
    log.Error("Invalid arguments: phase durations and steps must be > 0.");
    return false;
  }

  auto pe = CreatePulseEngine(eModelType::HumanAdultWholeBody, &log);
  // --- load initial baseline state ---
  if (!pe->SerializeFromFile(initialPatientState)) {
    log.Error("Could not load initial state: " + initialPatientState);
    return false;
  }

  // --- capture initial blood volume ---
  const double V0_mL = pe->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
  // --- compute targets and rates ---
  const double target1_mL = (1.0 - phase1_pct) * V0_mL;                    // after phase 1
  const double target2_mL = (1.0 - (phase1_pct + phase2_pct)) * V0_mL;     // after both phases
  const double fastRate_mL_per_min = (phase1_pct * V0_mL) / phase1_min;
  const double slowRate_mL_per_min = (phase2_pct * V0_mL) / phase2_min;

  oss << "Creating initial hemorrhagic patient state."
      << "\n\tV0(mL)=" << V0_mL
      << "\n\tTarget1(mL)=" << target1_mL
      << "\n\tTarget2(mL)=" << target2_mL
      << "\n\tPhase1(rate mL/min)=" << fastRate_mL_per_min
      << "\n\tPhase2(rate mL/min)=" << slowRate_mL_per_min;
  log.Info(oss);
  log.Info("Simulation running. Do not close the terminal.");

  // --- hemorrhage action setup (flow-rate driven) ---
  SEHemorrhage hemorrhage;
  hemorrhage.SetCompartment(eHemorrhage_Compartment::VenaCava);

  auto setFlowRate_mLmin = [&](double r_mLmin) -> bool
    {
      hemorrhage.GetFlowRate().SetValue(r_mLmin, VolumePerTimeUnit::mL_Per_min);
      if (!pe->ProcessAction(hemorrhage)) {
        log.Error("ProcessAction failed when setting hemorrhage flow rate.");
        return false;
      }
      return true;
    };

  auto advance_safely = [&](double dt_s) -> bool
    {
      if (!pe->AdvanceModelTime(dt_s, TimeUnit::s)) {
        log.Error("Engine failed to advance time.");
        return false;
      }
      return true;
    };

  // --- advance hemorrhage by phase ---
  auto run_phase_until = [&](const char* label, double rate_mLmin, double targetBV_mL) -> bool
    {
      if (!setFlowRate_mLmin(rate_mLmin))
        return false;

      double BV_mL = pe->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);
      while (BV_mL > targetBV_mL)
      {
        if (!advance_safely(step_s))
          return false;
        BV_mL = pe->GetCardiovascularSystem()->GetBloodVolume(VolumeUnit::mL);

        oss << "[" << label << "] BV=" << BV_mL << " mL ("
          << (BV_mL / V0_mL * 100.0) << "% of V0)";
        log.Info(oss);
      }
      return true;
    };

  // --- Phase 1 ---
  if (!run_phase_until("Phase 1", fastRate_mL_per_min, target1_mL))
  {
    log.Error("Unable to complete Phase 1 hemorrhage.");
    return false;
  }

  // --- brief stabilization between phases ---
  if (stabilize_s > 0.0)
  {
    if (!setFlowRate_mLmin(0.0))
      return false; // stop hemorrhage during the gap
    if (!advance_safely(stabilize_s))
      return false;
  }

  // --- Phase 2 ---
  if (!run_phase_until("Phase 2", slowRate_mL_per_min, target2_mL))
  {
    log.Error("Unable to complete Phase 2 hemorrhage.");
    return false;
  }

  // --- stop hemorrhage ---
  if (!setFlowRate_mLmin(0.0))
    return false;
  double MAP_mmHg = pe->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);
  oss << "Two-phase hemorrhage complete (flow-rate driven). "
    << "Current MAP: " << MAP_mmHg << " mmHg";
  log.Info(oss);

  // --- delay period with regular stepping ---
  if (delay_s > 0.0)
  {
    log.Info("Start delay period. No treatment until the end of delay.");
    double elapsed = 0.0;
    while (elapsed + 1e-9 < delay_s)
    {
      const double dt = std::min(step_s, delay_s - elapsed);
      if (!advance_safely(dt))
        return false;
      elapsed += dt;

      const double remaining = std::max(0.0, delay_s - elapsed);
      MAP_mmHg = pe->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);

      oss << "[Delay] Remaining: " << static_cast<int>(std::lround(remaining)) << " s"
        << " | MAP: " << MAP_mmHg << " mmHg";
      log.Info(oss);
    }
  }

  // --- save the hemorrhage state for reuse ---
  if (!pe->SerializeToFile(stateFilename))
  {
    log.Error("Failed to serialize hemorrhage state to file: " + stateFilename);
    return false;
  }
  return true;
}

bool HemorrhageResuscitationAlgorithms::Execute()
{
  std::string str;
  m_csvFilename = m_OutputDir+'/'+m_BaseName+".csv";
  m_logFilename = m_OutputDir+'/'+m_BaseName+".log";
  m_Pulse = CreatePulseEngine();
  m_Pulse->GetLogger()->LogToConsole(false);
  

  m_Pulse->GetLogger()->SetLogFile(m_logFilename);

  // Setup data requests
  auto& drm = m_Pulse->GetEngineTracker()->GetDataRequestManager();
  drm.CreatePhysiologyDataRequest("HeartRate", FrequencyUnit::Per_min);
  drm.CreatePhysiologyDataRequest("BloodVolume", VolumeUnit::mL);
  drm.CreatePhysiologyDataRequest("CardiacOutput", VolumePerTimeUnit::mL_Per_min);
  drm.CreatePhysiologyDataRequest("MeanArterialPressure", PressureUnit::mmHg);
  drm.CreatePhysiologyDataRequest("SystolicArterialPressure", PressureUnit::mmHg);
  drm.CreatePhysiologyDataRequest("DiastolicArterialPressure", PressureUnit::mmHg);
  drm.CreatePhysiologyDataRequest("HemoglobinContent", MassUnit::g);
  drm.CreatePhysiologyDataRequest("TotalHemorrhageRate", VolumePerTimeUnit::mL_Per_s);
  drm.CreatePhysiologyDataRequest("TotalHemorrhagedVolume", VolumeUnit::mL);
  drm.CreateActionCompartmentDataRequest("Hemorrhage", pulse::VascularCompartment::RightLeg,
    "FlowRate", VolumePerTimeUnit::mL_Per_s);
  drm.CreateActionCompartmentDataRequest("Hemorrhage", pulse::VascularCompartment::RightLeg,
    "TotalBloodLost", VolumeUnit::mL);
  drm.SetResultsFilename(m_csvFilename);
  drm.SetSamplesPerSecond(1.0);

  // Load baseline (post-hemorrhage state)
  if (!m_Pulse->SerializeFromFile(m_PatientState))
  {
    m_Reports.push_back("Failed to load baseline : " + m_PatientState);
    return false;
  }
  m_Status.Info("Initial Advance");
  m_Pulse->AdvanceModelTime();
  m_Status.Info("Initial Advance SUCCESS");

  // ---- Controllers (NE drip only) ----
  NE_DripParams ne_params{};
  NE_DripState  ne_state{};

  ne_params.weight_kg = m_Pulse->GetPatient().GetWeight(MassUnit::kg);
  ne_params.ne_bag_conc_mg_per_mL = m_Config.bag_conc_mg_per_mL;

  ne_params.ne_max_mcg_per_kg_min = m_Config.ne_max;
  ne_params.ne_step_up_mcg_per_kg_min = m_Config.ne_step;
  ne_params.ne_step_down_mcg_per_kg_min = m_Config.ne_step;

  // cadence for up-titration during low MAP modes
  ne_params.cd_emergency_s = 30;            // keep fast in emergency
  ne_params.cd_rescue_s = m_Config.drip_gap_s;    // sweep
  ne_params.cd_hypo_s = m_Config.drip_gap_s;    // sweep
  ne_params.cd_hyper_s = 300;           // step-down pacing

  // hypertension step-down scheduling
  ne_params.hyper_map_threshold_mmHg = m_Config.hyper_thr_mmHg; // sweeped "high" threshold
  ne_params.hyper_check_period_s = 120;
  ne_params.hyper_checks_needed = 3;

  // ---- Single saline bolus at t=0 of resuscitation ----
  if (!GiveSalineBolus(*m_Pulse, "Saline", m_Config.saline_mL, m_Config.saline_dur_s))
  {
    m_Reports.push_back("Initial saline bolus failed.");
    return false;
  }

  // ---- One-time blood transfusion (500 mL) at t=0 ----
  // Use the same duration as saline infusion
  const double blood_mL = 500.0;
  const double blood_dur_s = static_cast<double>(m_Config.saline_dur_s);
  if (!GiveBloodBolus(*m_Pulse, "WholeBlood", blood_mL, blood_dur_s))
  {
    m_Reports.push_back("Initial blood transfusion failed.");
    return false;
  }

  // ---- Resuscitation loop (6 hours) ----
  for (int t = 0; t < m_Config.TOTAL_S; t += m_Config.STEP_S)
  {
    const double map_now = m_Pulse->GetCardiovascularSystem()->GetMeanArterialPressure(PressureUnit::mmHg);

    // Runtime classifier using sweeped thresholds
    MapMode mode = ClassifyMAP_WithThresholds(
      map_now,
      static_cast<double>(m_Config.hypo_thr_mmHg),
      static_cast<double>(m_Config.hyper_thr_mmHg)
    );

    // NE drip control only (5-arg wrapper uses engine time internally)
    NE_DripStep(*m_Pulse, ne_params, ne_state, map_now, mode);

    // Breadcrumb every 5 minutes
    if ((t % (5 * 60)) == 0)
    {
      str = "\t\tMAP = " + pulse::cdm::to_string(map_now) + " mmHg \n"
          + "\t\tNE = " + pulse::cdm::to_string(ne_state.ne_mcg_per_kg_min) + " mcg / kg / min";
      m_Pulse->GetLogger()->Info("Status:\n" + str);
      m_Status.Info(m_BaseName + "@" + pulse::cdm::to_string(m_Pulse->GetSimulationTime(TimeUnit::min)) + "min \n" + str);
    }

    if (!AdvanceAndTrackTime_s(m_Config.STEP_S))
    {
      m_Reports.push_back("AdvanceAndTrackTime_s failed; abort scenario early.");
      return false;
    }
  }

  return true;
}

void HemorrhageResuscitationAlgorithms::StopCheck()
{
  if (m_Pulse->GetEventManager().IsEventActive(eEvent::CardiovascularCollapse))
  {
    m_StopRequested = true;
    m_Reports.push_back("Patient vasculature has collapsed.");
  }
}
