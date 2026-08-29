/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

namespace Pulse.CDM
{
  public class SESubstanceAerosol : SESubstanceAerosolization
  {
    protected SEScalarMassPerVolume concentration;
    protected string substance = "";

    public SESubstanceAerosol()
    {
      
    }

    public void Clear()
    {
      base.Clear();
      substance = "";
      if (concentration != null)
        concentration.Invalidate();
    }

    public void Copy(SESubstanceAerosol from)
    {
      base.Copy(from);
      this.substance = from.substance;
      if (from.HasConcentration())
        this.GetConcentration().Copy(from.GetConcentration());
    }

    public SEScalarMassPerVolume GetConcentration()
    {
      if (concentration == null)
        concentration = new SEScalarMassPerVolume();
      return concentration;
    }
    public bool HasConcentration() { return concentration == null ? false : concentration.IsValid(); }

    public bool HasSubstance() { return substance != null; }
    public string GetSubstance() { return substance; }
    public void SetSubstance(string s) { substance = s; }
  }
}
