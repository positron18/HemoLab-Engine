/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

using System;

namespace Pulse.CDM
{
  public class SEHistogramFractionVsLength : SEHistogram
  {
    protected LengthUnit lengthUnit;

    public void Copy(SEHistogramFractionVsLength from)
    {
      base.Copy(from);
      this.lengthUnit = from.lengthUnit;
    }

    public double[] GetFraction()
    {
      return this.dependent;
    }

    public void SetFraction(double[] data)
    {
      this.dependent = data;
      this.dependentUnit = "";
    }

    public new void SetIndependent(double[] data, LengthUnit unit)
    {
      this.independent = data;
      this.independentUnit = unit.ToString();
      this.lengthUnit = unit;
    }

    public new double[] GetInependent(LengthUnit unit)
    {
      return UnitConverter.Convert(independent, lengthUnit, unit);
    }

    public void SetLength(double[] data, LengthUnit unit)
    {
      this.independent = data;
      this.independentUnit = unit.ToString();
      this.lengthUnit = unit;
    }

    public double[] GetLength(LengthUnit unit)
    {
      return UnitConverter.Convert(independent, lengthUnit, unit);
    }

    public LengthUnit GetLengthUnit()
    {
      return lengthUnit;
    }

    public bool SetValues(double[] fractions, double[] lengths, LengthUnit unit)
    {
      SetFraction(fractions);
      SetLength(lengths, unit);
      return IsValid();
    }
  }
  
}
