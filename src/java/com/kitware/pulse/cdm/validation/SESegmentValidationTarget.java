/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
package com.kitware.pulse.cdm.validation;

import java.util.*;
import java.util.Map.Entry;

import com.kitware.pulse.cdm.bind.Validation.SegmentValidationTargetData;
import com.kitware.pulse.cdm.bind.Validation.SegmentValidationTargetEvaluationData;
import com.kitware.pulse.cdm.bind.Validation.eValidationGrade;

public class SESegmentValidationTarget extends SEValidationTarget
{
  public static class Evaluation
  {
    public eValidationGrade grade;
    public double           error;
    public double           change;
  }
  protected String comparisonFormula;
  protected String expressionJoin;
  protected Map<String, Evaluation> expressions = new HashMap<String, Evaluation>();
  
  public SESegmentValidationTarget()
  {
    super();
  }

  public void clear()
  {
    super.clear();
    comparisonFormula = null;
    expressionJoin = null;
    expressions.clear();
  }

  public static void load(SegmentValidationTargetData src, SESegmentValidationTarget dst)
  {
    SEValidationTarget.load(src.getValidationTarget(), dst);
    dst.comparisonFormula = src.getComparisonFormula();
    dst.expressionJoin = src.getExpressionJoin();
    for (Entry<String, SegmentValidationTargetEvaluationData> evalData : src.getExpressionMap().entrySet()) {
      Evaluation eval = new Evaluation();
      switch(evalData.getValue().getPercentCase())
      {
      case ERROR:
        eval.error = evalData.getValue().getError();
        break;
      case CHANGE:
        eval.change = evalData.getValue().getChange();
        break;
      case PERCENT_NOT_SET:
        break;
      default:
        break;
      }
      dst.expressions.put(evalData.getKey(), eval);
    }
  }
  public static SegmentValidationTargetData unload(SESegmentValidationTarget src)
  {
    SegmentValidationTargetData.Builder dst = SegmentValidationTargetData.newBuilder();
    unload(src,dst);
    return dst.build();
  }
  protected static void unload(SESegmentValidationTarget src, SegmentValidationTargetData.Builder dst)
  {
    SEValidationTarget.unload(src,dst.getValidationTargetBuilder());
    dst.setComparisonFormula(src.comparisonFormula);
    dst.setExpressionJoin(src.expressionJoin);
    for (Entry<String, Evaluation> eval : src.expressions.entrySet()) {
      SegmentValidationTargetEvaluationData.Builder evalData = SegmentValidationTargetEvaluationData.newBuilder();
      evalData.setGrade(eval.getValue().grade);
      evalData.setError(eval.getValue().error);
      evalData.setChange(eval.getValue().change);
      dst.putExpression(eval.getKey(), evalData.build());
    }
  }
  
  public String getComparisonFormula() { return comparisonFormula; }
  public void setComparisonFormula(String f) { comparisonFormula = f; }
  
  public String getExpressionJoin() { return expressionJoin; }
  public void setExpressionJoin(String f) { expressionJoin = f; }
  
  public Map<String, Evaluation> getExpressions() { return expressions; }
}
