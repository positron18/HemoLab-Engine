/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

namespace Pulse.CDM
{
  public class SESubstanceConcentration
  {
    protected SEScalarMassPerVolume concentration;
    protected string substance = "";

    public SESubstanceConcentration()
    {

    }

    public void Clear()
    {
      substance = "";
      if (concentration != null)
        concentration.Invalidate();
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

    public new string ToString()
    {
      if (!HasSubstance())
        return "";
      string str = "Concentration of " + substance + ": " + (HasConcentration() ? GetConcentration().ToString() : "None");
      return str;
    }
  }
}
