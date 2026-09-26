/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

using pulse.cdm.bind;
using System;

namespace Pulse.CDM
{
  public class SEFunction
  {
    protected double[] dependent;
    protected double[] independent;
    protected String dependentUnit;
    protected String independentUnit;

    public SEFunction()
    {
 
    }

    public void Copy(SEFunction from)
    {
      Invalidate();
      this.dependent = (double[])from.dependent.Clone();
      this.independent = (double[])from.independent.Clone();
      this.dependentUnit = from.dependentUnit;
      this.independentUnit = from.independentUnit;
    }

    virtual public bool IsValid()
    {
      if (this.dependent.Length == 0 || this.independent.Length == 0)
        return false;
      if (this.dependent.Length != this.independent.Length)
        return false;
      if (!IsValidDependentUnit(this.dependentUnit))
        return false;
      if (!IsValidIndependentUnit(this.independentUnit))
        return false;
      return true;
    }

    public bool IsValidDependentUnit(String unit)
    {
      return true;
    }

    public bool IsValidIndependentUnit(String unit)
    {
      return true;
    }

    public void Invalidate()
    {
      this.dependent = new double[0];
      this.independent = new double[0];
      this.dependentUnit = "";
      this.independentUnit = "";
    }

    public int Length()
    {
      return this.independent.Length;
    }

    public double[] GetDependent()
    {
      return this.dependent;
    }

    public void SetDependent(double[] data)
    {
      this.dependent = data;
      this.dependentUnit = "";
    }

    public double[] GetIndependent()
    {
      return this.independent;
    }

    public void SetIndependent(double[] data)
    {
      this.independent = data;
      this.independentUnit = "";
    }
  }
}
