/* Distributed under the Apache License, Version 2.0.
See accompanying NOTICE file for details.*/

#pragma once
class SESubstance;
class SESubstanceManager;

class CDM_DECL SESubstanceBioavailability : public Loggable
{
  friend class PBSubstance;//friend the serialization class
public:

  SESubstanceBioavailability(Logger* logger);
  virtual ~SESubstanceBioavailability();

  virtual void Clear();

  virtual const SEScalar* GetScalar(const std::string& name);

  virtual bool HasInhaled() const;
  virtual SEScalar0To1& GetInhaled();
  virtual double GetInhaled() const;

  virtual bool HasIntraarterial() const;
  virtual SEScalar0To1& GetIntraarterial();
  virtual double GetIntraarterial() const;

  virtual bool HasIntramuscular() const;
  virtual SEScalar0To1& GetIntramuscular();
  virtual double GetIntramuscular() const;

  virtual bool HasIntravenous() const;
  virtual SEScalar0To1& GetIntravenous();
  virtual double GetIntravenous() const;

protected:

  SEScalar0To1* m_Inhaled;
  SEScalar0To1* m_Intraarterial;
  SEScalar0To1* m_Intramuscular;
  SEScalar0To1* m_Intravenous;
};  