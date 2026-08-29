/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

using System.Collections.Generic;
using Google.Protobuf;

namespace Pulse.CDM
{
  public class PBEvents
  {
    public static void Load(pulse.cdm.bind.EventChangeListData src, List<SEEventChange> dst)
    {
      Serialize(src, dst);
    }
    public static void Serialize(pulse.cdm.bind.EventChangeListData src, List<SEEventChange> dst)
    {
      SEScalarTime simTime = new SEScalarTime();
      foreach (var change in src.EventChange)
      {
        dst.Add(new SEEventChange((eEvent)change.Event, change.Active, change.DurationS));
      }
    }
    public static bool SerializeFromString(string src, List<SEEventChange> dst)
    {
      try
      {
        pulse.cdm.bind.EventChangeListData data = JsonParser.Default.Parse<pulse.cdm.bind.EventChangeListData>(src);
        PBEvents.Load(data, dst);
      }
      catch (Google.Protobuf.InvalidJsonException)
      {
        return false;
      }
      return true;
    }

    public static pulse.cdm.bind.EventChangeListData Unload(List<SEEventChange> src)
    {
      pulse.cdm.bind.EventChangeListData dst = new pulse.cdm.bind.EventChangeListData();
      Serialize(src, dst);
      return dst;
    }
    public static void Serialize(List<SEEventChange> src, pulse.cdm.bind.EventChangeListData dst)
    {
      foreach (var change in src)
      {
        pulse.cdm.bind.EventChangeData c = new pulse.cdm.bind.EventChangeData();
        c.Event = (pulse.cdm.bind.eEvent)change.Event;
        c.Active = change.Active;
        c.DurationS = change.Duration_s;
        dst.EventChange.Add(c);
      }
    }
    public static string SerializeToString(List<SEEventChange> src)
    {
      var pb = PBEvents.Unload(src);
      return pb.ToString();
    }
  }
}
