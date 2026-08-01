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

public class SESubstanceAerosol extends SESubstanceConcentration
{
  protected SEScalarNegative1To1         bronchioleModifier;
  protected SEScalar0To1                 inflammationCoefficient;
  protected SEHistogramFractionVsLength  particulateSizeDistribution;
  
  public SESubstanceAerosol(String s)
  {
    super(s);
    if(s==null)
      throw new RuntimeException("Must provide a valid substance");
    this.substance=s;
  }
  
  public void clear()
  {
    if(this.bronchioleModifier!=null)
      this.bronchioleModifier.invalidate();
    if(this.inflammationCoefficient!=null)
      this.inflammationCoefficient.invalidate();
    if(this.particulateSizeDistribution!=null)
      this.particulateSizeDistribution.invalidate();
  }
  
  public boolean isValid()
  {
    // You don't have to have these, users can set them in simulation via actions
    if(!hasConcentration())// || !hasInflammationCoefficient() || !hasBronchioleModifier() || !hasParticulateSizeDistribution())
      return false;
    return true;
  }
  
  public static void load(SubstanceAerosolData src, SESubstanceAerosol dst)
  {
    dst.clear();
    if(src.hasConcentration())
      SEScalarMassPerVolume.load(src.getConcentration(), dst.getConcentration());
    
    if(src.hasAerosolization())
    {
      SubstanceAerosolizationData aerosolizaton = src.getAerosolization();
      if(aerosolizaton.hasBronchioleModifier())
        SEScalarNegative1To1.load(aerosolizaton.getBronchioleModifier(),dst.getBronchioleModifier());
      if(aerosolizaton.hasInflammationCoefficient())
        SEScalar0To1.load(aerosolizaton.getInflammationCoefficient(),dst.getInflammationCoefficient());
      if(aerosolizaton.hasParticulateSizeDistribution())
        SEHistogramFractionVsLength.load(aerosolizaton.getParticulateSizeDistribution(),dst.getParticulateSizeDistribution());
    }
  }
  public static SubstanceAerosolData unload(SESubstanceAerosol src)
  {
    if(!src.isValid())
      return null;
    
    SubstanceAerosolData.Builder dst = SubstanceAerosolData.newBuilder();
    unload(src,dst);
    return dst.build();
  }
  protected static void unload(SESubstanceAerosol src, SubstanceAerosolData.Builder dst)
  {
    dst.setName(src.substance);
    if(src.hasConcentration())
      dst.setConcentration(SEScalarMassPerVolume.unload(src.concentration)); 
    
    SubstanceAerosolizationData.Builder aerosolizationData = SubstanceAerosolizationData.newBuilder();
    if(src.hasBronchioleModifier())
      aerosolizationData.setBronchioleModifier(SEScalarNegative1To1.unload(src.getBronchioleModifier()));
    if(src.hasInflammationCoefficient())
      aerosolizationData.setInflammationCoefficient(SEScalar0To1.unload(src.getInflammationCoefficient()));
    if(src.hasParticulateSizeDistribution())
      aerosolizationData.setParticulateSizeDistribution(SEHistogramFractionVsLength.unload(src.getParticulateSizeDistribution()));
  }
  
  public SEScalarNegative1To1 getBronchioleModifier() 
  { 
    if(this.bronchioleModifier==null)
      this.bronchioleModifier=new SEScalarNegative1To1();
    return this.bronchioleModifier;
  }
  public boolean hasBronchioleModifier() {return this.bronchioleModifier==null?false:this.bronchioleModifier.isValid();}

  public SEScalar0To1 getInflammationCoefficient() 
  { 
    if(this.inflammationCoefficient==null)
      this.inflammationCoefficient=new SEScalar0To1();
    return this.inflammationCoefficient;
  }
  public boolean hasInflammationCoefficient() {return this.inflammationCoefficient==null?false:this.inflammationCoefficient.isValid();}

  
  public SEHistogramFractionVsLength getParticulateSizeDistribution() 
  { 
    if(this.particulateSizeDistribution==null)
      this.particulateSizeDistribution=new SEHistogramFractionVsLength();
    return this.particulateSizeDistribution;
  }
  public boolean hasParticulateSizeDistribution() {return this.particulateSizeDistribution==null?false:this.particulateSizeDistribution.isValid();}

}
