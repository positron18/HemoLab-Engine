/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
package com.kitware.pulse.cdm.engine;

import java.util.HashMap;
import java.util.Map;

import com.kitware.pulse.cdm.bind.Events.eEvent;

public class SEEventManager
{
  SEEventHandler handler;
  protected Map<eEvent,Boolean> states = new HashMap<>();
  
  public SEEventManager()
  {
  
  }
  
  public void clear()
  {
    handler = null;
    states.clear();
  }
  
  public void setEvent(eEvent e, boolean active)
  {
    this.states.put(e, active);
    
    if (this.handler != null)
      this.handler.handleEvent(e,active);
  }
  
  public boolean isEventActive(eEvent e)
  {
    if(!this.states.containsKey(e))
      return false;
    return this.states.get(e);
  }
  
  public void forwardEvents(SEEventHandler h)
  {
    this.handler = h;
  }
  
  public SEEventHandler getHandler()
  {
    return this.handler;
  }
}
