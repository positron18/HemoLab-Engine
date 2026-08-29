/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

namespace Pulse.CDM
{
  public class SESubstanceAerosolization
  {
    protected SEScalarNegative1To1 bronchiole_modifier;
    protected SEScalar0To1 inflammation_coefficient;
    protected SEHistogramFractionVsLength particulate_size_distribution;

    public SESubstanceAerosolization()
    {
      
    }

    public void Clear()
    {
      if (bronchiole_modifier != null)
        bronchiole_modifier.Invalidate();
      if (inflammation_coefficient != null)
        inflammation_coefficient.Invalidate();
      if (particulate_size_distribution != null)
        particulate_size_distribution.Invalidate();
    }

    public void Copy(SESubstanceAerosolization from)
    {
      Clear();
      if (from.HasBronchioleModifier())
        this.GetBronchioleModifier().Copy(from.GetBronchioleModifier());
      if (from.HasInflammationCoefficient())
        this.GetInflammationCoefficient().Copy(from.GetInflammationCoefficient());
      if (from.HasParticulateSizeDistribution())
        this.GetParticulateSizeDistribution().Copy(from.GetParticulateSizeDistribution());

    }

    public SEScalarNegative1To1 GetBronchioleModifier()
    {
      if (bronchiole_modifier == null)
        bronchiole_modifier = new SEScalarNegative1To1();
      return bronchiole_modifier;
    }
    public bool HasBronchioleModifier() { return bronchiole_modifier == null ? false : bronchiole_modifier.IsValid(); }

    public SEScalar0To1 GetInflammationCoefficient()
    {
      if (inflammation_coefficient == null)
        inflammation_coefficient = new SEScalar0To1();
      return inflammation_coefficient;
    }
    public bool HasInflammationCoefficient() { return inflammation_coefficient == null ? false : inflammation_coefficient.IsValid(); }

    public SEHistogramFractionVsLength GetParticulateSizeDistribution()
    {
      if (particulate_size_distribution == null)
        particulate_size_distribution = new SEHistogramFractionVsLength();
      return particulate_size_distribution;
    }
    public bool HasParticulateSizeDistribution() { return particulate_size_distribution == null ? false : particulate_size_distribution.IsValid(); }

  }
}
