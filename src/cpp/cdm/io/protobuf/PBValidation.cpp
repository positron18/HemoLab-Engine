/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#include "cdm/CommonDefs.h"
PUSH_PROTO_WARNINGS
#include "pulse/cdm/bind/Validation.pb.h"
POP_PROTO_WARNINGS
#include "cdm/io/protobuf/PBValidation.h"
#include "cdm/io/protobuf/PBUtils.h"
#include "cdm/engine/SEValidationTarget.h"
#include "cdm/utils/FileUtils.h"

void PBValidation::Serialize(const CDM_BIND::ValidationTargetData& src, SEValidationTarget& dst)
{
  dst.m_Header = src.header();
  dst.m_Reference = src.reference();
  dst.m_Notes = src.notes();
  dst.m_TableFormatting = src.tableformatting();

  dst.SetGoodPercentError(src.goodpercenterror());
  dst.SetFairPercentError(src.fairpercenterror());

  switch (src.Computed_case())
  {
  case CDM_BIND::ValidationTargetData::ComputedCase::kBool:
    dst.SetComputedBool(src.bool_());
  case CDM_BIND::ValidationTargetData::ComputedCase::kEnum:
    dst.SetComputedEnum(src.enum_());
    break;
  case CDM_BIND::ValidationTargetData::ComputedCase::kValue:
    dst.SetComputedValue(src.value());
  }

  if (src.has_grade())
    dst.SetGrade(eValidationGrade(src.grade()));
}
void PBValidation::Serialize(const SEValidationTarget& src, CDM_BIND::ValidationTargetData& dst)
{
  dst.set_header(src.m_Header);
  dst.set_reference(src.m_Reference);
  dst.set_notes(src.m_Notes);
  dst.set_tableformatting(src.m_TableFormatting);

  dst.set_bool_(src.GetComputedBool());
  dst.set_enum_(src.GetComputedEnum());
  dst.set_value(src.GetComputedValue());

  dst.set_goodpercenterror(src.GetGoodPercentError());
  dst.set_fairpercenterror(src.GetFairPercentError());

  dst.set_grade((CDM_BIND::eValidationGrade)src.GetGrade());
}
void PBValidation::Load(const CDM_BIND::SegmentValidationTargetData& src, SESegmentValidationTarget& dst)
{
  dst.Clear();
  PBValidation::Serialize(src, dst);
}
void PBValidation::Serialize(const CDM_BIND::SegmentValidationTargetData& src, SESegmentValidationTarget& dst)
{
  PBValidation::Serialize(src.validationtarget(), dst);
  dst.SetComparisonFormula(src.comparisonformula());
  dst.SetExpressionJoin(src.expressionjoin());

  // TODO Expressions
}
CDM_BIND::SegmentValidationTargetData* PBValidation::Unload(const SESegmentValidationTarget& src)
{
  CDM_BIND::SegmentValidationTargetData* dst = new CDM_BIND::SegmentValidationTargetData();
  PBValidation::Serialize(src, *dst);
  return dst;
}
void PBValidation::Serialize(const SESegmentValidationTarget& src, CDM_BIND::SegmentValidationTargetData& dst)
{
  PBValidation::Serialize(src, *dst.mutable_validationtarget());
  dst.set_comparisonformula(src.GetComparisonFormula());
  dst.set_expressionjoin(src.GetExpressionJoin());

  // TODO Expressions
}
void PBValidation::Load(const CDM_BIND::SegmentValidationSegmentData& src, std::vector<SESegmentValidationTarget*>& dst)
{
  PBValidation::Serialize(src, dst);
}
void PBValidation::Serialize(const CDM_BIND::SegmentValidationSegmentData& src, std::vector<SESegmentValidationTarget*>& dst)
{
  for (int i = 0; i < src.segmentvalidationtarget_size(); i++)
  {
    auto& data = src.segmentvalidationtarget()[i];
    SESegmentValidationTarget* tgt = new SESegmentValidationTarget();
    Load(data, *tgt);
    dst.push_back(tgt);
  }
}
bool PBValidation::SerializeFromString(const std::string& src, std::vector<SESegmentValidationTarget*>& dst, eSerializationFormat m, Logger* logger)
{
  CDM_BIND::SegmentValidationSegmentData data;
  if (!PBUtils::SerializeFromString(src, data, m, logger))
    return false;
  PBValidation::Serialize(data, dst);
  return true;
}
bool PBValidation::SerializeFromFile(const std::string& filename, std::vector<SESegmentValidationTarget*>& dst, Logger* logger)
{
  CDM_BIND::SegmentValidationSegmentData data;
  if (!PBUtils::SerializeFromFile(filename, data, logger))
    return false;
  PBValidation::Load(data, dst);
  return true;
}
CDM_BIND::SegmentValidationSegmentData* PBValidation::Unload(const std::vector<const SESegmentValidationTarget*>& src)
{
  CDM_BIND::SegmentValidationSegmentData* dst = new CDM_BIND::SegmentValidationSegmentData();
  PBValidation::Serialize(src, *dst);
  return dst;
}
void PBValidation::Serialize(const std::vector<const SESegmentValidationTarget*>& src, CDM_BIND::SegmentValidationSegmentData& dst)
{
  for (const SESegmentValidationTarget* vt : src)
  {
    PBValidation::Serialize(*vt, *dst.add_segmentvalidationtarget());
  }
}
bool PBValidation::SerializeToString(const std::vector<const SESegmentValidationTarget*>& src, std::string& output, eSerializationFormat m, Logger* logger)
{
  CDM_BIND::SegmentValidationSegmentData data;
  PBValidation::Serialize(src, data);
  if (!PBUtils::SerializeToString(data, output, m, logger))
    return false;
  return true;
}
bool PBValidation::SerializeToFile(const std::vector<const SESegmentValidationTarget*>& src, const std::string& filename, Logger* logger)
{
  CDM_BIND::SegmentValidationSegmentData data;
  PBValidation::Serialize(src, data);
  if (!PBUtils::SerializeToFile(data, filename, logger))
    return false;
  return true;
}

void PBValidation::Load(const CDM_BIND::TimeSeriesValidationTargetData& src, SETimeSeriesValidationTarget& dst)
{
  dst.Clear();
  PBValidation::Serialize(src, dst);
}
void PBValidation::Serialize(const CDM_BIND::TimeSeriesValidationTargetData& src, SETimeSeriesValidationTarget& dst)
{
  PBValidation::Serialize(src.validationtarget(), dst);

  dst.SetAssessment(src.assessment());
  dst.SetPatientSpecific(src.patientspecific());

  // This will set EvaluationType
  switch (src.Expected_case())
  {
  case CDM_BIND::TimeSeriesValidationTargetData::kTargetEnum:
    dst.SetTargetEnum(src.targetenum());
    break;
  case CDM_BIND::TimeSeriesValidationTargetData::kTargetValue:
    dst.SetTargetValue(src.targetvalue(), (SETimeSeriesValidationTarget::eEvaluationType)src.evaluationtype());
    break;
  case CDM_BIND::TimeSeriesValidationTargetData::kTargetRange:
    dst.SetTargetRange(src.targetrange().minimum(), src.targetrange().maximum(), (SETimeSeriesValidationTarget::eEvaluationType)src.evaluationtype());
    break;
  default: break;
  }

  dst.SetError(src.error());
}
CDM_BIND::TimeSeriesValidationTargetData* PBValidation::Unload(const SETimeSeriesValidationTarget& src)
{
  CDM_BIND::TimeSeriesValidationTargetData* dst = new CDM_BIND::TimeSeriesValidationTargetData();
  PBValidation::Serialize(src, *dst);
  return dst;
}
void PBValidation::Serialize(const SETimeSeriesValidationTarget& src, CDM_BIND::TimeSeriesValidationTargetData& dst)
{
  PBValidation::Serialize(src, *dst.mutable_validationtarget());

  dst.set_assessment(src.m_Assessment);
  dst.set_patientspecific(src.m_PatientSpecific);
  dst.set_evaluationtype((CDM_BIND::TimeSeriesValidationTargetData_eEvaluationType)src.m_EvaluationType);

  switch (src.m_ComparisonType)
  {
  case SETimeSeriesValidationTarget::eComparisonType::TargetEnum:
    dst.set_targetenum(src.m_TargetEnum);
    break;
  case SETimeSeriesValidationTarget::eComparisonType::TargetValue:
    dst.set_targetvalue(src.m_TargetValue);
    break;
  case SETimeSeriesValidationTarget::eComparisonType::TargetRange:
    dst.mutable_targetrange()->set_minimum(src.m_TargetMinimum);
    dst.mutable_targetrange()->set_maximum(src.m_TargetMaximum);
    break;
  case SETimeSeriesValidationTarget::eComparisonType::None:
    src.Warning("TimeSeriesValidationTarget "+src.GetHeader()+" does not have a comparision type");
    break;
  }

  dst.set_error(src.GetError());
}
void PBValidation::Load(const CDM_BIND::TimeSeriesValidationTargetListData& src, std::vector<SETimeSeriesValidationTarget*>& dst)
{
  PBValidation::Serialize(src, dst);
}
void PBValidation::Serialize(const CDM_BIND::TimeSeriesValidationTargetListData& src, std::vector<SETimeSeriesValidationTarget*>& dst)
{
  for (int i = 0; i < src.timeseriesvalidationtarget_size(); i++)
  {
    auto& data = src.timeseriesvalidationtarget()[i];
    SETimeSeriesValidationTarget* tgt = new SETimeSeriesValidationTarget();
    Load(data, *tgt);
    dst.push_back(tgt);
  }
}
bool PBValidation::SerializeFromString(const std::string& src, std::vector<SETimeSeriesValidationTarget*>& dst, eSerializationFormat m, Logger* logger)
{
  CDM_BIND::TimeSeriesValidationTargetListData data;
  if (!PBUtils::SerializeFromString(src, data, m, logger))
    return false;
  PBValidation::Serialize(data, dst);
  return true;
}
bool PBValidation::SerializeFromFile(const std::string& filename, std::vector<SETimeSeriesValidationTarget*>& dst, Logger* logger)
{
  CDM_BIND::TimeSeriesValidationTargetListData data;
  if (!PBUtils::SerializeFromFile(filename, data, logger))
    return false;
  PBValidation::Load(data, dst);
  return true;
}
CDM_BIND::TimeSeriesValidationTargetListData* PBValidation::Unload(const std::vector<const SETimeSeriesValidationTarget*>& src)
{
  CDM_BIND::TimeSeriesValidationTargetListData* dst = new CDM_BIND::TimeSeriesValidationTargetListData();
  PBValidation::Serialize(src, *dst);
  return dst;
}
void PBValidation::Serialize(const std::vector<const SETimeSeriesValidationTarget*>& src, CDM_BIND::TimeSeriesValidationTargetListData& dst)
{
  for (const SETimeSeriesValidationTarget* vt : src)
  {
    PBValidation::Serialize(*vt, *dst.add_timeseriesvalidationtarget());
  }
}
bool PBValidation::SerializeToString(const std::vector<const SETimeSeriesValidationTarget*>& src, std::string& output, eSerializationFormat m, Logger* logger)
{
  CDM_BIND::TimeSeriesValidationTargetListData data;
  PBValidation::Serialize(src, data);
  if (!PBUtils::SerializeToString(data, output, m, logger))
    return false;
  return true;
}
bool PBValidation::SerializeToFile(const std::vector<const SETimeSeriesValidationTarget*>& src, const std::string& filename, Logger* logger)
{
  CDM_BIND::TimeSeriesValidationTargetListData data;
  PBValidation::Serialize(src, data);
  if (!PBUtils::SerializeToFile(data, filename, logger))
    return false;
  return true;
}
