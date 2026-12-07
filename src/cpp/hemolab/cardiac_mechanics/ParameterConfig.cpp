#include "ParameterConfig.h"

#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace hemolab::cardiac {
namespace {

struct JsonValue;
using JsonObject = std::map<std::string, JsonValue, std::less<>>;
using JsonArray = std::vector<JsonValue>;

struct JsonValue {
    std::variant<std::nullptr_t, bool, double, std::string, JsonArray, JsonObject> data;
};

class JsonParser {
public:
    explicit JsonParser(std::string_view input) : input_(input) {}

    JsonValue parse()
    {
        skip_ws();
        JsonValue val = parse_value();
        skip_ws();
        if (pos_ != input_.size())
            throw std::runtime_error("Unexpected trailing characters in JSON config");
        return val;
    }

private:
    std::string_view input_;
    std::size_t pos_ = 0;

    void skip_ws()
    {
        while (pos_ < input_.size() && std::isspace(static_cast<unsigned char>(input_[pos_])))
            ++pos_;
    }

    char peek() const
    {
        if (pos_ >= input_.size())
            throw std::runtime_error("Unexpected end of JSON input");
        return input_[pos_];
    }

    char take()
    {
        char c = peek();
        ++pos_;
        return c;
    }

    void expect(std::string_view literal)
    {
        if (input_.substr(pos_, literal.size()) != literal)
            throw std::runtime_error("Malformed literal in JSON config");
        pos_ += literal.size();
    }

    JsonValue parse_value()
    {
        skip_ws();
        char c = peek();
        if (c == '{')
            return parse_object();
        if (c == '[')
            return parse_array();
        if (c == '"')
            return JsonValue{parse_string()};
        if (c == 't') {
            expect("true");
            return JsonValue{true};
        }
        if (c == 'f') {
            expect("false");
            return JsonValue{false};
        }
        if (c == 'n') {
            expect("null");
            return JsonValue{nullptr};
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c)))
            return JsonValue{parse_number()};
        throw std::runtime_error("Unexpected token in JSON config");
    }

    std::string parse_string()
    {
        if (take() != '"')
            throw std::runtime_error("Expected '\"'");
        std::string out;
        while (pos_ < input_.size()) {
            char c = take();
            if (c == '"')
                return out;
            if (static_cast<unsigned char>(c) < 0x20)
                throw std::runtime_error("Unescaped control character in JSON string");
            if (c == '\\') {
                char esc = take();
                switch (esc) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                default:
                    throw std::runtime_error("Unsupported escape sequence in JSON string");
                }
            } else {
                out.push_back(c);
            }
        }
        throw std::runtime_error("Unterminated JSON string");
    }

    double parse_number()
    {
        const std::size_t start = pos_;
        if (input_[pos_] == '-')
            ++pos_;
        if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_])))
            throw std::runtime_error("Malformed number in JSON config");
        if (input_[pos_] == '0') {
            ++pos_;
        } else {
            while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_])))
                ++pos_;
        }
        if (pos_ < input_.size() && input_[pos_] == '.') {
            ++pos_;
            if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_])))
                throw std::runtime_error("Malformed fraction in JSON number");
            while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_])))
                ++pos_;
        }
        if (pos_ < input_.size() && (input_[pos_] == 'e' || input_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < input_.size() && (input_[pos_] == '+' || input_[pos_] == '-'))
                ++pos_;
            if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_])))
                throw std::runtime_error("Malformed exponent in JSON number");
            while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_])))
                ++pos_;
        }
        std::string token(input_.substr(start, pos_ - start));
        errno = 0;
        char* end = nullptr;
        const double value = std::strtod(token.c_str(), &end);
        if (errno == ERANGE || end != token.c_str() + token.size() || !std::isfinite(value))
            throw std::runtime_error("Non-finite or unparseable JSON number");
        return value;
    }

    JsonValue parse_array()
    {
        take(); // '['
        JsonArray arr;
        skip_ws();
        if (peek() == ']') {
            take();
            return JsonValue{std::move(arr)};
        }
        while (true) {
            arr.push_back(parse_value());
            skip_ws();
            char c = take();
            if (c == ']')
                break;
            if (c != ',')
                throw std::runtime_error("Expected ',' or ']' in JSON array");
        }
        return JsonValue{std::move(arr)};
    }

    JsonValue parse_object()
    {
        take(); // '{'
        JsonObject obj;
        skip_ws();
        if (peek() == '}') {
            take();
            return JsonValue{std::move(obj)};
        }
        while (true) {
            skip_ws();
            std::string key = parse_string();
            skip_ws();
            if (take() != ':')
                throw std::runtime_error("Expected ':' in JSON object");
            JsonValue val = parse_value();
            if (!obj.emplace(std::move(key), std::move(val)).second)
                throw std::runtime_error("Duplicate key in JSON object");
            skip_ws();
            char c = take();
            if (c == '}')
                break;
            if (c != ',')
                throw std::runtime_error("Expected ',' or '}' in JSON object");
        }
        return JsonValue{std::move(obj)};
    }
};

const JsonObject& as_object(const JsonValue& v, std::string_view context)
{
    if (const auto* obj = std::get_if<JsonObject>(&v.data))
        return *obj;
    throw std::runtime_error("Expected JSON object for " + std::string(context));
}

bool as_bool(const JsonValue& v, std::string_view context)
{
    if (const auto* b = std::get_if<bool>(&v.data))
        return *b;
    throw std::runtime_error("Expected JSON boolean for " + std::string(context));
}

double as_double(const JsonValue& v, std::string_view context)
{
    if (const auto* d = std::get_if<double>(&v.data)) {
        if (!std::isfinite(*d))
            throw std::runtime_error("Non-finite number for " + std::string(context));
        return *d;
    }
    throw std::runtime_error("Expected JSON number for " + std::string(context));
}

const std::string& as_string(const JsonValue& v, std::string_view context)
{
    if (const auto* s = std::get_if<std::string>(&v.data))
        return *s;
    throw std::runtime_error("Expected JSON string for " + std::string(context));
}

template <std::size_t N>
std::array<double, N> as_double_array(const JsonValue& v, std::string_view context)
{
    const auto* arr = std::get_if<JsonArray>(&v.data);
    if (!arr || arr->size() != N)
        throw std::runtime_error("Expected JSON array of length " + std::to_string(N) + " for " + std::string(context));
    std::array<double, N> out{};
    for (std::size_t i = 0; i < N; ++i)
        out[i] = as_double((*arr)[i], context);
    return out;
}

[[noreturn]] void unknown_key(std::string_view section, std::string_view key)
{
    throw std::runtime_error("Unknown key '" + std::string(key) + "' in " + std::string(section));
}

void parse_ventricle(const JsonValue& v, VentricleParameters& out, std::string_view section)
{
    for (const auto& [k, val] : as_object(v, section)) {
        if (k == "reference_volume_mL")
            out.reference_volume_mL = as_double(val, k);
        else if (k == "end_systolic_elastance_mmHg_per_mL")
            out.end_systolic_elastance_mmHg_per_mL = as_double(val, k);
        else if (k == "passive_scale_mmHg")
            out.passive_scale_mmHg = as_double(val, k);
        else if (k == "passive_curvature_per_mL")
            out.passive_curvature_per_mL = as_double(val, k);
        else if (k == "cycle_s")
            out.cycle_s = as_double(val, k);
        else if (k == "systolic_fraction")
            out.systolic_fraction = as_double(val, k);
        else if (k == "linear_match_volume_mL")
            out.linear_match_volume_mL = as_double(val, k);
        else if (k == "passive_law")
            out.passive_law = passive_law_from_string(as_string(val, k));
        else if (k == "peak_fraction")
            out.peak_fraction = as_double(val, k);
        else if (k == "activation_onset_fraction")
            out.activation_onset_fraction = as_double(val, k);
        else
            unknown_key(section, k);
    }
}

void parse_atrium(const JsonValue& v, AtrialParameters& out, std::string_view section)
{
    for (const auto& [k, val] : as_object(v, section)) {
        if (k == "wall")
            parse_ventricle(val, out.wall, k);
        else if (k == "onset_before_ventricular_cycle")
            out.onset_before_ventricular_cycle = as_double(val, k);
        else if (k == "contraction_fraction")
            out.contraction_fraction = as_double(val, k);
        else
            unknown_key(section, k);
    }
}

void parse_septum(const JsonValue& v, SeptumParameters& out)
{
    for (const auto& [k, val] : as_object(v, "septum")) {
        if (k == "end_systolic_elastance_mmHg_per_mL")
            out.end_systolic_elastance_mmHg_per_mL = as_double(val, k);
        else if (k == "dead_volume_mL")
            out.dead_volume_mL = as_double(val, k);
        else if (k == "reference_volume_mL")
            out.reference_volume_mL = as_double(val, k);
        else if (k == "passive_scale_mmHg")
            out.passive_scale_mmHg = as_double(val, k);
        else if (k == "passive_curvature_per_mL")
            out.passive_curvature_per_mL = as_double(val, k);
        else
            unknown_key("septum", k);
    }
}

void parse_pericardium(const JsonValue& v, PericardiumParameters& out, std::string_view section)
{
    for (const auto& [k, val] : as_object(v, section)) {
        if (k == "reference_volume_mL")
            out.reference_volume_mL = as_double(val, k);
        else if (k == "pressure_scale_mmHg")
            out.pressure_scale_mmHg = as_double(val, k);
        else if (k == "stiffness_per_mL")
            out.stiffness_per_mL = as_double(val, k);
        else
            unknown_key(section, k);
    }
}

void parse_cardiopulmonary(const JsonValue& v, CardiopulmonaryParameters& out)
{
    for (const auto& [k, val] : as_object(v, "cardiopulmonary")) {
        if (k == "collapse_weight")
            out.collapse_weight = as_double(val, k);
        else if (k == "waterfall_leak")
            out.waterfall_leak = as_double(val, k);
        else if (k == "caval_compliance_mL_per_mmHg")
            out.caval_compliance_mL_per_mmHg = as_double(val, k);
        else if (k == "caval_allocation_mL")
            out.caval_allocation_mL = as_double(val, k);
        else if (k == "extra_alveolar_exponent")
            out.extra_alveolar_exponent = as_double(val, k);
        else if (k == "alveolar_exponent")
            out.alveolar_exponent = as_double(val, k);
        else
            unknown_key("cardiopulmonary", k);
    }
}

void parse_arterial(const JsonValue& v, ArterialParameters& out)
{
    for (const auto& [k, val] : as_object(v, "arterial")) {
        if (k == "systemic_stiffness")
            out.systemic_stiffness = as_double(val, k);
        else if (k == "pulmonary_stiffness")
            out.pulmonary_stiffness = as_double(val, k);
        else if (k == "dynamic_valves")
            out.dynamic_valves = as_bool(val, k);
        else if (k == "aortic_valve_resistance")
            out.aortic_valve_resistance = as_double(val, k);
        else if (k == "pulmonary_valve_resistance")
            out.pulmonary_valve_resistance = as_double(val, k);
        else if (k == "mitral_valve_resistance")
            out.mitral_valve_resistance = as_double(val, k);
        else if (k == "tricuspid_valve_resistance")
            out.tricuspid_valve_resistance = as_double(val, k);
        else if (k == "dynamic_valve_open_resistance")
            out.dynamic_valve_open_resistance = as_double_array<4>(val, k);
        else if (k == "dynamic_valve_opening_s")
            out.dynamic_valve_opening_s = as_double_array<4>(val, k);
        else if (k == "dynamic_valve_closing_s")
            out.dynamic_valve_closing_s = as_double_array<4>(val, k);
        else if (k == "dynamic_valve_gradient_scale_mmHg")
            out.dynamic_valve_gradient_scale_mmHg = as_double(val, k);
        else if (k == "systemic_axial_resistance_scale")
            out.systemic_axial_resistance_scale = as_double(val, k);
        else if (k == "abdominal_native_resistance_fraction")
            out.abdominal_native_resistance_fraction = as_double(val, k);
        else if (k == "pulmonary_native_resistance_fraction")
            out.pulmonary_native_resistance_fraction = as_double(val, k);
        else if (k == "systemic_inertance_scale")
            out.systemic_inertance_scale = as_double(val, k);
        else if (k == "pulmonary_inertance_scale")
            out.pulmonary_inertance_scale = as_double(val, k);
        else if (k == "systemic_compliance_fractions")
            out.systemic_compliance_fractions = as_double_array<5>(val, k);
        else if (k == "pulmonary_trunk_compliance_fraction")
            out.pulmonary_trunk_compliance_fraction = as_double(val, k);
        else if (k == "wall_nonlinearity_gain")
            out.wall_nonlinearity_gain = as_double(val, k);
        else
            unknown_key("arterial", k);
    }
}

void parse_coronary(const JsonValue& v, CoronaryParameters& out)
{
    for (const auto& [k, val] : as_object(v, "coronary")) {
        if (k == "compression")
            out.compression = as_bool(val, k);
        else if (k == "autoregulation")
            out.autoregulation = as_bool(val, k);
        else if (k == "energetics")
            out.energetics = as_bool(val, k);
        else if (k == "contractility_feedback")
            out.contractility_feedback = as_bool(val, k);
        else if (k == "inlet_resistance_multiplier")
            out.inlet_resistance_multiplier = as_double_array<2>(val, k);
        else if (k == "lv_territory_fraction")
            out.lv_territory_fraction = as_double(val, k);
        else if (k == "resistance_scale")
            out.resistance_scale = as_double(val, k);
        else if (k == "feeder_fraction")
            out.feeder_fraction = as_double(val, k);
        else if (k == "minimum_tone")
            out.minimum_tone = as_double(val, k);
        else if (k == "maximum_tone")
            out.maximum_tone = as_double(val, k);
        else if (k == "compression_fraction")
            out.compression_fraction = as_double_array<2>(val, k);
        else if (k == "storage_compliance_mL_per_mmHg")
            out.storage_compliance_mL_per_mmHg = as_double(val, k);
        else if (k == "reference_perfusion_mmHg")
            out.reference_perfusion_mmHg = as_double(val, k);
        else if (k == "pva_o2_slope_mL_per_mmHg_mL")
            out.pva_o2_slope_mL_per_mmHg_mL = as_double(val, k);
        else if (k == "excitation_o2_per_beat_mL")
            out.excitation_o2_per_beat_mL = as_double_array<2>(val, k);
        else if (k == "basal_o2_mL_per_s")
            out.basal_o2_mL_per_s = as_double_array<2>(val, k);
        else if (k == "demand_reference_mL_per_s")
            out.demand_reference_mL_per_s = as_double_array<2>(val, k);
        else if (k == "metabolic_demand_gain")
            out.metabolic_demand_gain = as_double(val, k);
        else if (k == "metabolic_extraction_gain")
            out.metabolic_extraction_gain = as_double(val, k);
        else if (k == "extraction_setpoint")
            out.extraction_setpoint = as_double(val, k);
        else if (k == "max_metabolic_dilation")
            out.max_metabolic_dilation = as_double(val, k);
        else if (k == "max_extraction")
            out.max_extraction = as_double(val, k);
        else if (k == "deficit_threshold")
            out.deficit_threshold = as_double(val, k);
        else if (k == "max_contractility_reduction")
            out.max_contractility_reduction = as_double(val, k);
        else if (k == "deficit_rise_tau_s")
            out.deficit_rise_tau_s = as_double(val, k);
        else if (k == "deficit_recovery_tau_s")
            out.deficit_recovery_tau_s = as_double(val, k);
        else
            unknown_key("coronary", k);
    }
}

void parse_native_vascular(const JsonValue& v, NativeVascularParameters& out)
{
    for (const auto& [k, val] : as_object(v, "native_vascular")) {
        if (k == "systemic_resistance_scale")
            out.systemic_resistance_scale = as_double(val, k);
        else if (k == "pulmonary_resistance_scale")
            out.pulmonary_resistance_scale = as_double(val, k);
        else if (k == "venous_compliance_scale")
            out.venous_compliance_scale = as_double(val, k);
        else
            unknown_key("native_vascular", k);
    }
}

void parse_parameters_object(const JsonValue& v, BiventricularParameters& out)
{
    for (const auto& [k, val] : as_object(v, "parameters")) {
        if (k == "lv")
            parse_ventricle(val, out.lv, "lv");
        else if (k == "rv")
            parse_ventricle(val, out.rv, "rv");
        else if (k == "coupling")
            out.coupling = coupling_mode_from_string(as_string(val, k));
        else if (k == "septum")
            parse_septum(val, out.septum);
        else if (k == "pericardium")
            parse_pericardium(val, out.pericardium, "pericardium");
        else if (k == "la")
            parse_atrium(val, out.la, "la");
        else if (k == "ra")
            parse_atrium(val, out.ra, "ra");
        else if (k == "four_chamber_pericardium")
            parse_pericardium(val, out.four_chamber_pericardium, "four_chamber_pericardium");
        else if (k == "cardiopulmonary")
            parse_cardiopulmonary(val, out.cardiopulmonary);
        else if (k == "arterial")
            parse_arterial(val, out.arterial);
        else if (k == "coronary")
            parse_coronary(val, out.coronary);
        else if (k == "native_vascular")
            parse_native_vascular(val, out.native_vascular);
        else
            unknown_key("parameters", k);
    }
}

void validate_chamber_wall(const VentricleParameters& p, std::string_view label)
{
    auto fail = [&](std::string_view msg) {
        throw std::invalid_argument(std::string(label) + ": " + std::string(msg));
    };
    if (!std::isfinite(p.reference_volume_mL) || p.reference_volume_mL < 0.0)
        fail("reference_volume_mL must be finite and >= 0");
    if (!std::isfinite(p.end_systolic_elastance_mmHg_per_mL) || p.end_systolic_elastance_mmHg_per_mL <= 0.0)
        fail("end_systolic_elastance_mmHg_per_mL must be finite and > 0");
    if (!std::isfinite(p.passive_scale_mmHg) || p.passive_scale_mmHg < 0.0)
        fail("passive_scale_mmHg must be finite and >= 0");
    if (!std::isfinite(p.passive_curvature_per_mL) || p.passive_curvature_per_mL < 0.0)
        fail("passive_curvature_per_mL must be finite and >= 0");
    if (!std::isfinite(p.cycle_s) || p.cycle_s <= 0.0)
        fail("cycle_s must be finite and > 0");
    if (!std::isfinite(p.systolic_fraction) || p.systolic_fraction <= 0.0 || p.systolic_fraction >= 1.0)
        fail("systolic_fraction must be in (0, 1)");
    if (!std::isfinite(p.linear_match_volume_mL) || p.linear_match_volume_mL <= 0.0)
        fail("linear_match_volume_mL must be finite and > 0");
    if (!std::isfinite(p.peak_fraction) || p.peak_fraction <= 0.0 || p.peak_fraction >= 1.0)
        fail("peak_fraction must be in (0, 1)");
    if (!std::isfinite(p.activation_onset_fraction) || p.activation_onset_fraction < 0.0 || p.activation_onset_fraction >= 1.0)
        fail("activation_onset_fraction must be in [0, 1)");
}

void write_indent(std::ostringstream& os, int indent)
{
    for (int i = 0; i < indent; ++i)
        os << ' ';
}

void write_num(std::ostringstream& os, double v)
{
    if (!std::isfinite(v))
        throw std::invalid_argument("Cannot serialize non-finite floating-point parameter");
    os << std::setprecision(17) << v;
}

template <std::size_t N>
void write_array(std::ostringstream& os, const std::array<double, N>& arr)
{
    os << '[';
    for (std::size_t i = 0; i < N; ++i) {
        if (i > 0)
            os << ", ";
        write_num(os, arr[i]);
    }
    os << ']';
}

void write_ventricle(std::ostringstream& os, const VentricleParameters& p, int indent)
{
    os << "{\n";
    write_indent(os, indent + 2); os << "\"reference_volume_mL\": "; write_num(os, p.reference_volume_mL); os << ",\n";
    write_indent(os, indent + 2); os << "\"end_systolic_elastance_mmHg_per_mL\": "; write_num(os, p.end_systolic_elastance_mmHg_per_mL); os << ",\n";
    write_indent(os, indent + 2); os << "\"passive_scale_mmHg\": "; write_num(os, p.passive_scale_mmHg); os << ",\n";
    write_indent(os, indent + 2); os << "\"passive_curvature_per_mL\": "; write_num(os, p.passive_curvature_per_mL); os << ",\n";
    write_indent(os, indent + 2); os << "\"cycle_s\": "; write_num(os, p.cycle_s); os << ",\n";
    write_indent(os, indent + 2); os << "\"systolic_fraction\": "; write_num(os, p.systolic_fraction); os << ",\n";
    write_indent(os, indent + 2); os << "\"linear_match_volume_mL\": "; write_num(os, p.linear_match_volume_mL); os << ",\n";
    write_indent(os, indent + 2); os << "\"passive_law\": \"" << to_string(p.passive_law) << "\",\n";
    write_indent(os, indent + 2); os << "\"peak_fraction\": "; write_num(os, p.peak_fraction); os << ",\n";
    write_indent(os, indent + 2); os << "\"activation_onset_fraction\": "; write_num(os, p.activation_onset_fraction); os << "\n";
    write_indent(os, indent); os << '}';
}

void write_atrium(std::ostringstream& os, const AtrialParameters& p, int indent)
{
    os << "{\n";
    write_indent(os, indent + 2); os << "\"wall\": "; write_ventricle(os, p.wall, indent + 2); os << ",\n";
    write_indent(os, indent + 2); os << "\"onset_before_ventricular_cycle\": "; write_num(os, p.onset_before_ventricular_cycle); os << ",\n";
    write_indent(os, indent + 2); os << "\"contraction_fraction\": "; write_num(os, p.contraction_fraction); os << "\n";
    write_indent(os, indent); os << '}';
}

void write_septum(std::ostringstream& os, const SeptumParameters& p, int indent)
{
    os << "{\n";
    write_indent(os, indent + 2); os << "\"end_systolic_elastance_mmHg_per_mL\": "; write_num(os, p.end_systolic_elastance_mmHg_per_mL); os << ",\n";
    write_indent(os, indent + 2); os << "\"dead_volume_mL\": "; write_num(os, p.dead_volume_mL); os << ",\n";
    write_indent(os, indent + 2); os << "\"reference_volume_mL\": "; write_num(os, p.reference_volume_mL); os << ",\n";
    write_indent(os, indent + 2); os << "\"passive_scale_mmHg\": "; write_num(os, p.passive_scale_mmHg); os << ",\n";
    write_indent(os, indent + 2); os << "\"passive_curvature_per_mL\": "; write_num(os, p.passive_curvature_per_mL); os << "\n";
    write_indent(os, indent); os << '}';
}

void write_pericardium(std::ostringstream& os, const PericardiumParameters& p, int indent)
{
    os << "{\n";
    write_indent(os, indent + 2); os << "\"reference_volume_mL\": "; write_num(os, p.reference_volume_mL); os << ",\n";
    write_indent(os, indent + 2); os << "\"pressure_scale_mmHg\": "; write_num(os, p.pressure_scale_mmHg); os << ",\n";
    write_indent(os, indent + 2); os << "\"stiffness_per_mL\": "; write_num(os, p.stiffness_per_mL); os << "\n";
    write_indent(os, indent); os << '}';
}

void write_cardiopulmonary(std::ostringstream& os, const CardiopulmonaryParameters& p, int indent)
{
    os << "{\n";
    write_indent(os, indent + 2); os << "\"collapse_weight\": "; write_num(os, p.collapse_weight); os << ",\n";
    write_indent(os, indent + 2); os << "\"waterfall_leak\": "; write_num(os, p.waterfall_leak); os << ",\n";
    write_indent(os, indent + 2); os << "\"caval_compliance_mL_per_mmHg\": "; write_num(os, p.caval_compliance_mL_per_mmHg); os << ",\n";
    write_indent(os, indent + 2); os << "\"caval_allocation_mL\": "; write_num(os, p.caval_allocation_mL); os << ",\n";
    write_indent(os, indent + 2); os << "\"extra_alveolar_exponent\": "; write_num(os, p.extra_alveolar_exponent); os << ",\n";
    write_indent(os, indent + 2); os << "\"alveolar_exponent\": "; write_num(os, p.alveolar_exponent); os << "\n";
    write_indent(os, indent); os << '}';
}

void write_arterial(std::ostringstream& os, const ArterialParameters& p, int indent)
{
    os << "{\n";
    write_indent(os, indent + 2); os << "\"systemic_stiffness\": "; write_num(os, p.systemic_stiffness); os << ",\n";
    write_indent(os, indent + 2); os << "\"pulmonary_stiffness\": "; write_num(os, p.pulmonary_stiffness); os << ",\n";
    write_indent(os, indent + 2); os << "\"dynamic_valves\": " << (p.dynamic_valves ? "true" : "false") << ",\n";
    write_indent(os, indent + 2); os << "\"aortic_valve_resistance\": "; write_num(os, p.aortic_valve_resistance); os << ",\n";
    write_indent(os, indent + 2); os << "\"pulmonary_valve_resistance\": "; write_num(os, p.pulmonary_valve_resistance); os << ",\n";
    write_indent(os, indent + 2); os << "\"mitral_valve_resistance\": "; write_num(os, p.mitral_valve_resistance); os << ",\n";
    write_indent(os, indent + 2); os << "\"tricuspid_valve_resistance\": "; write_num(os, p.tricuspid_valve_resistance); os << ",\n";
    write_indent(os, indent + 2); os << "\"dynamic_valve_open_resistance\": "; write_array(os, p.dynamic_valve_open_resistance); os << ",\n";
    write_indent(os, indent + 2); os << "\"dynamic_valve_opening_s\": "; write_array(os, p.dynamic_valve_opening_s); os << ",\n";
    write_indent(os, indent + 2); os << "\"dynamic_valve_closing_s\": "; write_array(os, p.dynamic_valve_closing_s); os << ",\n";
    write_indent(os, indent + 2); os << "\"dynamic_valve_gradient_scale_mmHg\": "; write_num(os, p.dynamic_valve_gradient_scale_mmHg); os << ",\n";
    write_indent(os, indent + 2); os << "\"systemic_axial_resistance_scale\": "; write_num(os, p.systemic_axial_resistance_scale); os << ",\n";
    write_indent(os, indent + 2); os << "\"abdominal_native_resistance_fraction\": "; write_num(os, p.abdominal_native_resistance_fraction); os << ",\n";
    write_indent(os, indent + 2); os << "\"pulmonary_native_resistance_fraction\": "; write_num(os, p.pulmonary_native_resistance_fraction); os << ",\n";
    write_indent(os, indent + 2); os << "\"systemic_inertance_scale\": "; write_num(os, p.systemic_inertance_scale); os << ",\n";
    write_indent(os, indent + 2); os << "\"pulmonary_inertance_scale\": "; write_num(os, p.pulmonary_inertance_scale); os << ",\n";
    write_indent(os, indent + 2); os << "\"systemic_compliance_fractions\": "; write_array(os, p.systemic_compliance_fractions); os << ",\n";
    write_indent(os, indent + 2); os << "\"pulmonary_trunk_compliance_fraction\": "; write_num(os, p.pulmonary_trunk_compliance_fraction); os << ",\n";
    write_indent(os, indent + 2); os << "\"wall_nonlinearity_gain\": "; write_num(os, p.wall_nonlinearity_gain); os << "\n";
    write_indent(os, indent); os << '}';
}

void write_coronary(std::ostringstream& os, const CoronaryParameters& p, int indent)
{
    os << "{\n";
    write_indent(os, indent + 2); os << "\"compression\": " << (p.compression ? "true" : "false") << ",\n";
    write_indent(os, indent + 2); os << "\"autoregulation\": " << (p.autoregulation ? "true" : "false") << ",\n";
    write_indent(os, indent + 2); os << "\"energetics\": " << (p.energetics ? "true" : "false") << ",\n";
    write_indent(os, indent + 2); os << "\"contractility_feedback\": " << (p.contractility_feedback ? "true" : "false") << ",\n";
    write_indent(os, indent + 2); os << "\"inlet_resistance_multiplier\": "; write_array(os, p.inlet_resistance_multiplier); os << ",\n";
    write_indent(os, indent + 2); os << "\"lv_territory_fraction\": "; write_num(os, p.lv_territory_fraction); os << ",\n";
    write_indent(os, indent + 2); os << "\"resistance_scale\": "; write_num(os, p.resistance_scale); os << ",\n";
    write_indent(os, indent + 2); os << "\"feeder_fraction\": "; write_num(os, p.feeder_fraction); os << ",\n";
    write_indent(os, indent + 2); os << "\"minimum_tone\": "; write_num(os, p.minimum_tone); os << ",\n";
    write_indent(os, indent + 2); os << "\"maximum_tone\": "; write_num(os, p.maximum_tone); os << ",\n";
    write_indent(os, indent + 2); os << "\"compression_fraction\": "; write_array(os, p.compression_fraction); os << ",\n";
    write_indent(os, indent + 2); os << "\"storage_compliance_mL_per_mmHg\": "; write_num(os, p.storage_compliance_mL_per_mmHg); os << ",\n";
    write_indent(os, indent + 2); os << "\"reference_perfusion_mmHg\": "; write_num(os, p.reference_perfusion_mmHg); os << ",\n";
    write_indent(os, indent + 2); os << "\"pva_o2_slope_mL_per_mmHg_mL\": "; write_num(os, p.pva_o2_slope_mL_per_mmHg_mL); os << ",\n";
    write_indent(os, indent + 2); os << "\"excitation_o2_per_beat_mL\": "; write_array(os, p.excitation_o2_per_beat_mL); os << ",\n";
    write_indent(os, indent + 2); os << "\"basal_o2_mL_per_s\": "; write_array(os, p.basal_o2_mL_per_s); os << ",\n";
    write_indent(os, indent + 2); os << "\"demand_reference_mL_per_s\": "; write_array(os, p.demand_reference_mL_per_s); os << ",\n";
    write_indent(os, indent + 2); os << "\"metabolic_demand_gain\": "; write_num(os, p.metabolic_demand_gain); os << ",\n";
    write_indent(os, indent + 2); os << "\"metabolic_extraction_gain\": "; write_num(os, p.metabolic_extraction_gain); os << ",\n";
    write_indent(os, indent + 2); os << "\"extraction_setpoint\": "; write_num(os, p.extraction_setpoint); os << ",\n";
    write_indent(os, indent + 2); os << "\"max_metabolic_dilation\": "; write_num(os, p.max_metabolic_dilation); os << ",\n";
    write_indent(os, indent + 2); os << "\"max_extraction\": "; write_num(os, p.max_extraction); os << ",\n";
    write_indent(os, indent + 2); os << "\"deficit_threshold\": "; write_num(os, p.deficit_threshold); os << ",\n";
    write_indent(os, indent + 2); os << "\"max_contractility_reduction\": "; write_num(os, p.max_contractility_reduction); os << ",\n";
    write_indent(os, indent + 2); os << "\"deficit_rise_tau_s\": "; write_num(os, p.deficit_rise_tau_s); os << ",\n";
    write_indent(os, indent + 2); os << "\"deficit_recovery_tau_s\": "; write_num(os, p.deficit_recovery_tau_s); os << "\n";
    write_indent(os, indent); os << '}';
}

void write_native_vascular(std::ostringstream& os, const NativeVascularParameters& p, int indent)
{
    os << "{\n";
    write_indent(os, indent + 2); os << "\"systemic_resistance_scale\": "; write_num(os, p.systemic_resistance_scale); os << ",\n";
    write_indent(os, indent + 2); os << "\"pulmonary_resistance_scale\": "; write_num(os, p.pulmonary_resistance_scale); os << ",\n";
    write_indent(os, indent + 2); os << "\"venous_compliance_scale\": "; write_num(os, p.venous_compliance_scale); os << "\n";
    write_indent(os, indent); os << '}';
}

void write_parameters(std::ostringstream& os, const BiventricularParameters& p, int indent)
{
    os << "{\n";
    write_indent(os, indent + 2); os << "\"coupling\": \"" << to_string(p.coupling) << "\",\n";
    write_indent(os, indent + 2); os << "\"lv\": "; write_ventricle(os, p.lv, indent + 2); os << ",\n";
    write_indent(os, indent + 2); os << "\"rv\": "; write_ventricle(os, p.rv, indent + 2); os << ",\n";
    write_indent(os, indent + 2); os << "\"la\": "; write_atrium(os, p.la, indent + 2); os << ",\n";
    write_indent(os, indent + 2); os << "\"ra\": "; write_atrium(os, p.ra, indent + 2); os << ",\n";
    write_indent(os, indent + 2); os << "\"septum\": "; write_septum(os, p.septum, indent + 2); os << ",\n";
    write_indent(os, indent + 2); os << "\"pericardium\": "; write_pericardium(os, p.pericardium, indent + 2); os << ",\n";
    write_indent(os, indent + 2); os << "\"four_chamber_pericardium\": "; write_pericardium(os, p.four_chamber_pericardium, indent + 2); os << ",\n";
    write_indent(os, indent + 2); os << "\"cardiopulmonary\": "; write_cardiopulmonary(os, p.cardiopulmonary, indent + 2); os << ",\n";
    write_indent(os, indent + 2); os << "\"arterial\": "; write_arterial(os, p.arterial, indent + 2); os << ",\n";
    write_indent(os, indent + 2); os << "\"coronary\": "; write_coronary(os, p.coronary, indent + 2); os << ",\n";
    write_indent(os, indent + 2); os << "\"native_vascular\": "; write_native_vascular(os, p.native_vascular, indent + 2); os << "\n";
    write_indent(os, indent); os << '}';
}

} // namespace

std::string_view to_string(CardiacMode mode)
{
    switch (mode) {
    case CardiacMode::LVOnly: return "lv_only";
    case CardiacMode::Biventricular: return "biventricular";
    case CardiacMode::FourChamber: return "four_chamber";
    case CardiacMode::Cardiopulmonary: return "cardiopulmonary";
    case CardiacMode::AdvancedVascular: return "advanced_vascular";
    case CardiacMode::Coronary: return "coronary";
    }
    throw std::invalid_argument("Unsupported CardiacMode");
}

CardiacMode cardiac_mode_from_string(std::string_view text)
{
    if (text == "lv_only" || text == "LVOnly") return CardiacMode::LVOnly;
    if (text == "biventricular" || text == "Biventricular") return CardiacMode::Biventricular;
    if (text == "four_chamber" || text == "FourChamber") return CardiacMode::FourChamber;
    if (text == "cardiopulmonary" || text == "Cardiopulmonary") return CardiacMode::Cardiopulmonary;
    if (text == "advanced_vascular" || text == "AdvancedVascular") return CardiacMode::AdvancedVascular;
    if (text == "coronary" || text == "Coronary") return CardiacMode::Coronary;
    throw std::invalid_argument("Unknown CardiacMode: " + std::string(text));
}

std::string_view to_string(CouplingMode mode)
{
    switch (mode) {
    case CouplingMode::Uncoupled: return "uncoupled";
    case CouplingMode::SeptumOnly: return "septum_only";
    case CouplingMode::SeptumAndPericardium: return "septum_and_pericardium";
    case CouplingMode::PericardiumOnly: return "pericardium_only";
    }
    throw std::invalid_argument("Unsupported CouplingMode");
}

CouplingMode coupling_mode_from_string(std::string_view text)
{
    if (text == "uncoupled" || text == "Uncoupled") return CouplingMode::Uncoupled;
    if (text == "septum_only" || text == "SeptumOnly") return CouplingMode::SeptumOnly;
    if (text == "septum_and_pericardium" || text == "SeptumAndPericardium") return CouplingMode::SeptumAndPericardium;
    if (text == "pericardium_only" || text == "PericardiumOnly") return CouplingMode::PericardiumOnly;
    throw std::invalid_argument("Unknown CouplingMode: " + std::string(text));
}

std::string_view to_string(PassiveLaw law)
{
    switch (law) {
    case PassiveLaw::Exponential: return "exponential";
    case PassiveLaw::MatchedLinear: return "matched_linear";
    }
    throw std::invalid_argument("Unsupported PassiveLaw");
}

PassiveLaw passive_law_from_string(std::string_view text)
{
    if (text == "exponential" || text == "Exponential") return PassiveLaw::Exponential;
    if (text == "matched_linear" || text == "MatchedLinear") return PassiveLaw::MatchedLinear;
    throw std::invalid_argument("Unknown PassiveLaw: " + std::string(text));
}

void validate_biventricular_parameters(const BiventricularParameters& parameters)
{
    validate_chamber_wall(parameters.lv, "lv");
    validate_chamber_wall(parameters.rv, "rv");
    validate_chamber_wall(parameters.la.wall, "la.wall");
    validate_chamber_wall(parameters.ra.wall, "ra.wall");

    auto check_atrium = [](const AtrialParameters& a, std::string_view name) {
        if (!std::isfinite(a.onset_before_ventricular_cycle) || a.onset_before_ventricular_cycle < 0.0 ||
            a.onset_before_ventricular_cycle >= 1.0)
            throw std::invalid_argument(std::string(name) + ": onset_before_ventricular_cycle must be in [0, 1)");
        if (!std::isfinite(a.contraction_fraction) || a.contraction_fraction < 0.0 || a.contraction_fraction > 2.0)
            throw std::invalid_argument(std::string(name) + ": contraction_fraction must be in [0, 2]");
    };
    check_atrium(parameters.la, "la");
    check_atrium(parameters.ra, "ra");

    const auto& s = parameters.septum;
    if (!std::isfinite(s.end_systolic_elastance_mmHg_per_mL) || s.end_systolic_elastance_mmHg_per_mL <= 0.0 ||
        !std::isfinite(s.dead_volume_mL) || s.dead_volume_mL < 0.0 ||
        !std::isfinite(s.reference_volume_mL) || s.reference_volume_mL < 0.0 ||
        !std::isfinite(s.passive_scale_mmHg) || s.passive_scale_mmHg < 0.0 ||
        !std::isfinite(s.passive_curvature_per_mL) || s.passive_curvature_per_mL < 0.0)
        throw std::invalid_argument("Invalid SeptumParameters");

    auto check_pcd = [](const PericardiumParameters& p, std::string_view name) {
        if (!std::isfinite(p.reference_volume_mL) || p.reference_volume_mL <= 0.0 ||
            !std::isfinite(p.pressure_scale_mmHg) || p.pressure_scale_mmHg < 0.0 ||
            !std::isfinite(p.stiffness_per_mL) || p.stiffness_per_mL < 0.0)
            throw std::invalid_argument("Invalid " + std::string(name));
    };
    check_pcd(parameters.pericardium, "pericardium");
    check_pcd(parameters.four_chamber_pericardium, "four_chamber_pericardium");

    CardiopulmonaryMechanics::validate(parameters.cardiopulmonary);
    ArterialMechanics::validate(parameters.arterial);
    CoronaryMechanics::validate(parameters.coronary);

    const auto& nv = parameters.native_vascular;
    if (!std::isfinite(nv.systemic_resistance_scale) || nv.systemic_resistance_scale <= 0.0 ||
        !std::isfinite(nv.pulmonary_resistance_scale) || nv.pulmonary_resistance_scale <= 0.0 ||
        !std::isfinite(nv.venous_compliance_scale) || nv.venous_compliance_scale <= 0.0)
        throw std::invalid_argument("NativeVascularParameters scales must be finite and > 0");
}

CalibrationConfig parse_calibration_config(std::string_view json)
{
    CalibrationConfig config;
    const JsonValue root = JsonParser(json).parse();
    for (const auto& [k, val] : as_object(root, "calibration_config")) {
        if (k == "schema_version") {
            if (as_string(val, k) != "hemolab-engine-config-v1")
                throw std::runtime_error("Unsupported schema_version in calibration config");
        } else if (k == "mode") {
            config.mode = cardiac_mode_from_string(as_string(val, k));
        } else if (k == "parameters") {
            parse_parameters_object(val, config.parameters);
        } else {
            unknown_key("calibration_config", k);
        }
    }
    validate_biventricular_parameters(config.parameters);
    return config;
}

CalibrationConfig load_calibration_config(const std::filesystem::path& file)
{
    std::ifstream in(file);
    if (!in)
        throw std::runtime_error("Unable to open calibration config file: " + file.string());
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return parse_calibration_config(buffer.str());
}

std::string serialize_calibration_config(const CalibrationConfig& config)
{
    validate_biventricular_parameters(config.parameters);
    std::ostringstream os;
    os << "{\n"
       << "  \"schema_version\": \"hemolab-engine-config-v1\",\n"
       << "  \"mode\": \"" << to_string(config.mode) << "\",\n"
       << "  \"parameters\": ";
    write_parameters(os, config.parameters, 2);
    os << "\n}\n";
    return os.str();
}

void save_calibration_config(const std::filesystem::path& file, const CalibrationConfig& config)
{
    std::ofstream out(file);
    if (!out)
        throw std::runtime_error("Unable to write calibration config file: " + file.string());
    out << serialize_calibration_config(config);
    if (!out)
        throw std::runtime_error("Failed writing calibration config file: " + file.string());
}

BiventricularParameters parse_biventricular_parameters(std::string_view json, BiventricularParameters base)
{
    const JsonValue root = JsonParser(json).parse();
    parse_parameters_object(root, base);
    validate_biventricular_parameters(base);
    return base;
}

std::string serialize_biventricular_parameters(const BiventricularParameters& parameters)
{
    validate_biventricular_parameters(parameters);
    std::ostringstream os;
    write_parameters(os, parameters, 0);
    os << '\n';
    return os.str();
}

} // namespace hemolab::cardiac
