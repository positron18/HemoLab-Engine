/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

namespace Pulse.CDM
{
  public class SEAcuteAnemia : SEPatientAction
  {
    protected SEScalar0To1 reductionFactor;

    public SEAcuteAnemia()
    {
      reductionFactor = null;
    }

    public override void Clear()
    {
      base.Clear();
      if (reductionFactor != null)
        reductionFactor.Invalidate();
    }

    public override bool IsValid()
    {
      return HasReductionFactor();
    }

    public bool HasReductionFactor()
    {
      return reductionFactor == null ? false : reductionFactor.IsValid();
    }
    public SEScalar0To1 GetReductionFactor()
    {
      if (reductionFactor == null)
        reductionFactor = new SEScalar0To1();
      return reductionFactor;
    }
  }
}