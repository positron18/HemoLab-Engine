/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
package com.kitware.pulse.cdm.validation;

import com.kitware.pulse.cdm.bind.Validation.ValidationTargetData;
import com.kitware.pulse.cdm.bind.Validation.eValidationGrade;

public class SEValidationTarget
{
  protected String  header;
  protected String  reference;
  protected String  notes;
  protected String  tableFormatting;
  
  protected double  goodPercentError;
  protected double  fairPercentError;

  protected boolean computedBool;
  protected String  computedEnum;
  protected double  computedValue;
  
  public eValidationGrade grade;

  
  public SEValidationTarget()
  {
    clear();
  }
  
  public void clear()
  {
    header           = "";
    reference        = "";
    notes            = "";
    tableFormatting  = "";
    
    goodPercentError = Double.NaN;
    fairPercentError = Double.NaN;
    
    computedBool     = false;
    computedEnum     = null;
    computedValue    = Double.NaN;
    
    grade            = eValidationGrade.UNRECOGNIZED;
  }
  
  public static void load(ValidationTargetData src, SEValidationTarget dst)
  {
    dst.header = src.getHeader();
    dst.reference = src.getReference();
    dst.notes = src.getNotes();
    dst.tableFormatting = src.getTableFormatting();
    
    dst.goodPercentError = src.getGoodPercentError();
    dst.fairPercentError = src.getFairPercentError();
    
    switch(src.getComputedCase())
    {
    case BOOL:
      dst.setComputedBool(src.getBool());
      break;
    case ENUM:
      dst.setComputedEnum(src.getEnum());
      break;
    case VALUE:
      dst.setComputedValue(src.getValue());
      break;
    default:
        break;
    }
    dst.grade = src.getGrade();
  }
  public static ValidationTargetData unload(SEValidationTarget src)
  {
    ValidationTargetData.Builder dst = ValidationTargetData.newBuilder();
    unload(src,dst);
    return dst.build();
  }
  protected static void unload(SEValidationTarget src, ValidationTargetData.Builder dst)
  {
    dst.setHeader(src.header);
    dst.setReference(src.reference);
    dst.setNotes(src.notes);
    dst.setTableFormatting(src.tableFormatting);
    
    dst.setGoodPercentError(src.goodPercentError);
    dst.setFairPercentError(src.fairPercentError);
    
    if(src.hasComputedValue())
      dst.setValue(src.computedValue);
    else if(src.hasComputedEnum())
      dst.setEnum(src.computedEnum);
    else if(src.hasComputedBool())
      dst.setBool(src.computedBool);
    
    dst.setGrade(src.grade);
  }
  
  public String getHeader() { return header; }
  public void setHeader(String h) { header = h; }

  public String getReference() { return reference; }
  public void setReference(String c) { reference = c; }

  public String getNotes() { return notes; }
  public void setNotes(String n) { notes = n; }
  
  public String getTableFormatting() { return tableFormatting; }
  public void setTableFormatting(String n) { tableFormatting = n; }
  
  public double getGoodPercentError() { return goodPercentError; }
  public void setGoodPercentError(double d) { goodPercentError = d; }
  
  public double getFairPercentError() { return fairPercentError; }
  public void setFairPercentError(double d) { fairPercentError = d; }

  public boolean hasComputedBool() { return computedEnum==null && Double.isNaN(computedValue); }
  public boolean getComputedBool() { return computedBool; }
  public void setComputedBool(boolean b)
  {
    computedBool = b;
    computedEnum = null;
    computedValue = Double.NaN;
  }
  

  public boolean hasComputedEnum() { return computedEnum!=null; }
  public String getComputedEnum() { return computedEnum; }
  public void setComputedEnum(String e)
  {
    computedEnum = e;
    computedValue = Double.NaN;
  }
  
  public boolean hasComputedValue() { return !Double.isNaN(computedValue); }
  public double getComputedValue() { return computedValue; }
  public void setComputedValue(double v)
  {
    computedEnum = null;
    computedValue = v;
  }
  
  public eValidationGrade getGrade() { return grade; }
  public void setComputedValue(eValidationGrade g) { grade = g; }
  
}
