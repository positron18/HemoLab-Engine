/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

using Google.Protobuf;
using System.Collections.Generic;
using System.IO;

namespace Pulse.CDM
{
  public class PBSubstance
  {
    #region SESubstanceAerosolization
    public static void Load(pulse.cdm.bind.SubstanceAerosolizationData src, SESubstanceAerosolization dst)
    {
      Serialize(src, dst);
    }
    public static void Serialize(pulse.cdm.bind.SubstanceAerosolizationData src, SESubstanceAerosolization dst)
    {
      dst.Clear();
      if (src.BronchioleModifier != null)
        PBProperty.Load(src.BronchioleModifier, dst.GetBronchioleModifier());
      if (src.InflammationCoefficient != null)
        PBProperty.Load(src.InflammationCoefficient, dst.GetInflammationCoefficient());
      if (src.ParticulateSizeDistribution != null)
        PBProperty.Load(src.ParticulateSizeDistribution, dst.GetParticulateSizeDistribution());
    }

    public static bool SerializeFromString(string src, SESubstanceAerosolization dst)
    {
      try
      {
        pulse.cdm.bind.SubstanceAerosolizationData data = JsonParser.Default.Parse<pulse.cdm.bind.SubstanceAerosolizationData>(src);
        PBSubstance.Load(data, dst);
      }
      catch (Google.Protobuf.InvalidProtocolBufferException)
      {
        return false;
      }
      return true;
    }

    public static pulse.cdm.bind.SubstanceAerosolizationData Unload(SESubstanceAerosolization src)
    {
      pulse.cdm.bind.SubstanceAerosolizationData dst = new pulse.cdm.bind.SubstanceAerosolizationData();
      Serialize(src, dst);
      return dst;
    }
    public static void Serialize(SESubstanceAerosolization src, pulse.cdm.bind.SubstanceAerosolizationData dst)
    {
      if (src.HasBronchioleModifier())
        dst.BronchioleModifier = PBProperty.Unload(src.GetBronchioleModifier());
      if (src.HasInflammationCoefficient())
        dst.InflammationCoefficient = PBProperty.Unload(src.GetInflammationCoefficient());
      if (src.HasParticulateSizeDistribution())
        dst.ParticulateSizeDistribution = PBProperty.Unload(src.GetParticulateSizeDistribution());
    }
    public static string SerializeToString(SESubstanceAerosolization src)
    {
      var pb = PBSubstance.Unload(src);
      return pb.ToString();
    }
    #endregion

    #region SESubstanceAerosol
    public static void Load(pulse.cdm.bind.SubstanceAerosolData src, SESubstanceAerosol dst)
    {
      Serialize(src, dst);
    }
    public static void Serialize(pulse.cdm.bind.SubstanceAerosolData src, SESubstanceAerosol dst)
    {
      dst.Clear();
      dst.SetSubstance(src.Name);
      if (src.Concentration != null)
        PBProperty.Load(src.Concentration, dst.GetConcentration());
    }

    public static bool SerializeFromString(string src, SESubstanceAerosol dst)
    {
      try
      {
        pulse.cdm.bind.SubstanceAerosolData data = JsonParser.Default.Parse<pulse.cdm.bind.SubstanceAerosolData>(src);
        PBSubstance.Load(data, dst);
      }
      catch (Google.Protobuf.InvalidProtocolBufferException)
      {
        return false;
      }
      return true;
    }

    public static pulse.cdm.bind.SubstanceAerosolData Unload(SESubstanceAerosol src)
    {
      pulse.cdm.bind.SubstanceAerosolData dst = new pulse.cdm.bind.SubstanceAerosolData();
      Serialize(src, dst);
      return dst;
    }
    public static void Serialize(SESubstanceAerosol src, pulse.cdm.bind.SubstanceAerosolData dst)
    {
      dst.Name = src.GetSubstance();
      if (src.HasConcentration())
        dst.Concentration = PBProperty.Unload(src.GetConcentration());
      dst.Aerosolization = new pulse.cdm.bind.SubstanceAerosolizationData();
      PBSubstance.Serialize(src, dst.Aerosolization);
    }
    public static string SerializeToString(SESubstanceAerosol src)
    {
      var pb = PBSubstance.Unload(src);
      return pb.ToString();
    }
    #endregion
  }
}

