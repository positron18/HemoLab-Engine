/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

namespace Pulse.CDM
{
  public enum eDefibrillate : int
  {
    NoShock = 0,
    Synchronized,
    Unsynchronized
  }

  public enum eHeartRhythm : int
  {
    NormalSinus = 0,
    SinusBradycardia,
    SinusTachycardia,
    SinusPulselessElectricalActivity,
    Asystole,
    CoarseVentricularFibrillation,
    FineVentricularFibrillation,
    PulselessVentricularTachycardia,
    StableVentricularTachycardia,
    UnstableVentricularTachycardia
  }

   public class SEArrhythmia : SEPatientAction
  {
    protected eDefibrillate defibrillation;
    protected eHeartRhythm  rhythm;

    public SEArrhythmia()
    {
      defibrillation = eDefibrillate.NoShock;
      rhythm = eHeartRhythm.NormalSinus;
    }

    public override void Clear()
    {
      base.Clear();
      defibrillation = eDefibrillate.NoShock;
      rhythm = eHeartRhythm.NormalSinus;
    }

    public override bool IsValid()
    {
      return true;
    }

    public eDefibrillate GetDefibrillation()
    {
      return defibrillation;
    }
    public void SetDefibrillation(eDefibrillate d)
    {
      defibrillation = d;
    }

    public eHeartRhythm GetRhythm()
    {
      return rhythm;
    }
    public void SetRhythm(eHeartRhythm r)
    {
      rhythm = r;
    }
  }
}
