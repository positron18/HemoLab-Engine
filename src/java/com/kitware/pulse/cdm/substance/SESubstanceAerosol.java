/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.substance;

// This is a combination of SESubstanceAerosolization and SESubstanceConcentration
// Just copying the aerosolization methods

import com.kitware.pulse.cdm.bind.Substance.SubstanceAerosolData;
import com.kitware.pulse.cdm.bind.Substance.SubstanceAerosolizationData;
import com.kitware.pulse.cdm.properties.SEHistogramFractionVsLength;
import com.kitware.pulse.cdm.properties.SEScalar0To1;
import com.kitware.pulse.cdm.properties.SEScalarMassPerVolume;
import com.kitware.pulse.cdm.properties.SEScalarNegative1To1;

public class SESubstanceAerosol extends SESubstanceAerosolization
{
  protected SEScalarMassPerVolume  concentration;
  protected String                 substance = "";
  
  public SESubstanceAerosol()
  {
    
  }
  
  public void clear()
  {
    super.clear();
    this.substance = "";
    if(this.concentration!=null)
      this.concentration.invalidate();
  }
  
  public static void load(SubstanceAerosolData src, SESubstanceAerosol dst)
  {
    dst.clear();
    SESubstanceAerosolization.load(src.getAerosolization(), dst);
    dst.substance = src.getName();
    if(src.hasConcentration())
      SEScalarMassPerVolume.load(src.getConcentration(), dst.getConcentration());
  }
  public static SubstanceAerosolData unload(SESubstanceAerosol src)
  {
    SubstanceAerosolData.Builder dst = SubstanceAerosolData.newBuilder();
    unload(src,dst);
    return dst.build();
  }
  protected static void unload(SESubstanceAerosol src, SubstanceAerosolData.Builder dst)
  {
    dst.setAerosolization(SESubstanceAerosolization.unload(src));
    dst.setName(src.substance);
    if(src.hasConcentration())
      dst.setConcentration(SEScalarMassPerVolume.unload(src.concentration)); 
  }
  
  public SEScalarMassPerVolume getConcentration() 
  { 
    if(this.concentration==null)
      this.concentration=new SEScalarMassPerVolume();
    return this.concentration;
  }
  public boolean hasConcentration() {return this.concentration==null?false:this.concentration.isValid();}
  
  public boolean hasSubstance() { return substance != null; }
  public String getSubstance() { return this.substance; }
  public void setSubstance(String s) { this.substance = s; }
}
