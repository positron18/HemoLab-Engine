# Distributed under the Apache License, Version 2.0.
# See accompanying NOTICE file for details.

import math

from pulse.study.in_the_moment.triage_protocols import AVPU


def calculate_triss_score(vitals: dict, injuries: dict):
    # https://www.mdapp.co/trauma-injury-severity-score-triss-calculator-277/

    # Age
    age = vitals["age_yr"]
    age_index = 0
    if age > 55:
        age_index = 1

    # Glasgow Coma Scale
    gcs = 0
    gcs_code = 0
    # https://www.mdcalc.com/calc/64/glasgow-coma-scale-score-gcs#evidence (keep clicking evidence button)
    avpu = vitals["avpu"]
    if avpu == AVPU.Unresponsive:
        # Assuming no eye-opening, no verbal response, flexor and extensor reactions
        gcs = 3
        gcs_code = 0
    elif avpu == AVPU.Pain:
        # Assuming eye-opening to pain stimulus,
        # Inappropriate words with no sentences
        # Movement toward pressure/pain
        gcs = 8
        gcs_code = 2
    elif avpu == AVPU.Voice:
        gcs = 12  # Assuming eye open to auditory stimulus, oriented responses, conscious obeying of motor commands
        gcs_code = 3
    else:  # ALERT
        gcs = 15  # Assuming spontaneous opening, oriented responses, conscious obeying of motor commands
        gcs_code = 4

    # Systolic Blood Pressure
    sbp = vitals["systolic_pressure_mmHg"]
    if sbp >= 89:
        sbp_code = 4
    elif 76 <= sbp < 89:
        sbp_code = 3
    elif 50 <= sbp < 75:
        sbp_code = 2
    elif 1 <= sbp < 50:
        sbp_code = 1
    else:
        sbp_code = 0

    rr = vitals["respiratory_rate_bpm"]
    if 10 <= rr <= 29:
        rr_code = 4
    elif rr > 29:
        rr_code = 3
    elif 6 <= rr < 10:
        rr_code = 2
    elif 1 <= rr < 6:
        rr_code = 1
    else:
        rr_code = 0

    revised_trauma_score = gcs_code * 0.9368 + sbp_code * 0.7326 + rr_code * 0.2908

    # Find the highest severity injury
    # TODO Current implementation is limited when used to calculate vitals of a intervened casualty
    # TODO We really need to get the max_severity of an untreated injury
    max_severity = 0
    for injury in injuries:
        if injury["severity"] > max_severity:
            max_severity = injury["severity"]

    # ref: Schluter et al.
    # ISS has values from 0 to 75
    # Only the highest AIS score in each body region is used. The
    # three most severely injured body regions have their score
    # squared and added together to produce the ISS. An AIS of 6 in
    # any anatomic region represents a fatal injury and automatically
    # scores an ISS of 75, regardless of other injuries
    # This data set does not separate head and neck and facial injuries
    # This data set also only supports poly trauma on the thorax
    # Meaning we can just square the max severity for our ISS score
    # since our severity is AIS
    iss = max_severity * max_severity
    # Override iss if severity is high enough
    if max_severity == 6.0:
        iss = 75

    # https://www.mdapp.co/trauma-injury-severity-score-triss-calculator-277/
    if vitals["blunt_trauma"]:
        triss = -0.4499 + 0.8085 * revised_trauma_score - 0.0835 * iss - 1.7430 * age_index
    else:
        triss = -2.5355 + 0.9934 * revised_trauma_score - 0.0651 * iss - 1.1360 * age_index

    pd_survival = 1 / (1 + math.exp(-triss)) * 100

    return pd_survival


def calculate_news_score(vitals: dict):
    # https://www.mdcalc.com/calc/1873/national-early-warning-score-news#next-steps
    news = 0

    # Respiration Rate
    if 8 < vitals["respiratory_rate_bpm"] < 12:
        news = news + 1
    elif 21 <= vitals["respiratory_rate_bpm"] < 25:
        news = news + 2
    else:
        news = news + 3

    # O2 Saturation
    sp_o2 = vitals["spO2"]
    if 0.94 <= sp_o2 < 0.96:
        news = news + 1
    elif 0.92 <= sp_o2 < 0.94:
        news = news + 2
    elif sp_o2 < 0.92:
        news = news + 3

    # TODO temperature

    # Systolic Blood Pressure
    sbp = vitals["systolic_pressure_mmHg"]
    if sbp >= 220 or sbp <= 90:
        news = news + 3
    elif 91 < sbp < 100:
        news = news + 2
    elif 100 <= sbp < 110:
        news = news + 1

    # Heart Rate
    hr = vitals["heart_rate_bpm"]
    if hr <= 40 or hr >= 131:
        news = news + 3
    elif 131 > hr >= 110:
        news = news + 2
    elif 110 > hr >= 90:
        news = news + 1
    elif 90 > hr > 40:
        news = news + 1

    # AVPU
    if not vitals["avpu"] == AVPU.Alert:
        news = news + 3

    return news
