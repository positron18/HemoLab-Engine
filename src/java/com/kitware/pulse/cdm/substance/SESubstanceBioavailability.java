/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

package com.kitware.pulse.cdm.substance;


import com.kitware.pulse.cdm.bind.Substance.SubstanceBioavailabilityData;
import com.kitware.pulse.cdm.properties.SEScalar0To1;

public class SESubstanceBioavailability
{
  protected SEScalar0To1  inhaled;
  protected SEScalar0To1  intraarterial;
  protected SEScalar0To1  intramuscular;
  protected SEScalar0To1  intravenous;
  
  public SESubstanceBioavailability()
  {

  }
  
  public void clear()
  {
    if(this.inhaled!=null)
      this.inhaled.invalidate();
    if(this.intraarterial!=null)
      this.intraarterial.invalidate();
    if(this.intramuscular!=null)
      this.intramuscular.invalidate();
    if(this.intravenous!=null)
      this.intravenous.invalidate();
  }
  
  public void copy(SESubstanceBioavailability from)
  {
    if(from.hasInhaled())
      this.getInhaled().set(from.getInhaled());
    if(from.hasIntraarterial())
      this.getIntraarterial().set(from.getIntraarterial());
    if(from.hasIntramuscular())
      this.getIntramuscular().set(from.getIntramuscular());
    if(from.hasIntravenous())
      this.getIntravenous().set(from.getIntravenous());
  }
  
  public static void load(SubstanceBioavailabilityData src, SESubstanceBioavailability dst)
  {
    dst.clear();
    if(src.hasInhaled())
      SEScalar0To1.load(src.getInhaled(), dst.getInhaled());
    if(src.hasIntraarterial())
      SEScalar0To1.load(src.getIntraarterial(), dst.getIntraarterial());
    if(src.hasIntramuscular())
      SEScalar0To1.load(src.getIntramuscular(), dst.getIntramuscular());
    if(src.hasIntravenous())
      SEScalar0To1.load(src.getIntravenous(), dst.getIntravenous());
  }
  public static SubstanceBioavailabilityData unload(SESubstanceBioavailability src)
  {
    SubstanceBioavailabilityData.Builder dst = SubstanceBioavailabilityData.newBuilder();
    SESubstanceBioavailability.unload(src,dst);
    return dst.build();
  }
  protected static void unload(SESubstanceBioavailability src, SubstanceBioavailabilityData.Builder dst)
  {
    if(src.hasInhaled())
      dst.setInhaled(SEScalar0To1.unload(src.inhaled));
    if(src.hasIntraarterial())
      dst.setIntraarterial(SEScalar0To1.unload(src.intraarterial));
    if(src.hasIntramuscular())
      dst.setIntramuscular(SEScalar0To1.unload(src.intramuscular));
    if(src.hasIntravenous())
      dst.setIntravenous(SEScalar0To1.unload(src.intravenous));
  }
  
  public SEScalar0To1 getInhaled() 
  { 
    if(this.inhaled==null)
      this.inhaled=new SEScalar0To1();
    return this.inhaled;
  }
  public boolean hasInhaled() {return this.inhaled==null?false:this.inhaled.isValid();}
  
  public SEScalar0To1 getIntraarterial() 
  { 
    if(this.intraarterial==null)
      this.intraarterial=new SEScalar0To1();
    return this.intraarterial;
  }
  public boolean hasIntraarterial() {return this.intraarterial==null?false:this.intraarterial.isValid();}
  
  public SEScalar0To1 getIntramuscular() 
  { 
    if(this.intramuscular==null)
      this.intramuscular=new SEScalar0To1();
    return this.intramuscular;
  }
  public boolean hasIntramuscular() {return this.intramuscular==null?false:this.intramuscular.isValid();}
  
  public SEScalar0To1 getIntravenous() 
  { 
    if(this.intravenous==null)
      this.intravenous=new SEScalar0To1();
    return this.intravenous;
  }
  public boolean hasIntravenous() {return this.intravenous==null?false:this.intravenous.isValid();}
}
