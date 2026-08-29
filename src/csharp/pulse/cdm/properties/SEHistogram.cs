/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

using System;

namespace Pulse.CDM
{
  public class SEHistogram : SEFunction
  {

    override public bool IsValid()
    {
      if (dependent.Length == 0 || independent.Length == 0)
        return false;
      if (dependent.Length == 1 && independent.Length == 1)
        return true; // This short form is supported, it means everything is in 1 bin
      if (dependent.Length + 1 != independent.Length)
      {
        Console.Out.WriteLine("Histogram: Size mismatch between boundaries and bins.");
        return false;
      }
      return true;
    }

    public int NumberOfBins()
    {
      if (IsValid())
        return dependent.Length;
      return 0;
    }
    public int NumberOfBoundaries()
    {
      if (IsValid())
        return independent.Length;
      return 0;
    }
  }
}
