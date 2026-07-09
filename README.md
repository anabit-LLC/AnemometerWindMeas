# AnemometerWindMeas
This sketch is from Anabit's YouTube video tutorial entitled "How to Measure Wind Speed from a Pulsed Output Anemometer" 
  The video covers how to make wind speed measurements (m/s and MPH) from a pulsed output Anemometer. The video uses 
  Anabit's AIoT SenseNode development board to make the wind measurements. This code was was developed and only tested 
  with a ESP32-S3 MCU (what is on the AIoT SenseNode). Be sure to review constants used for the Anemometer calculations 
  you may need to adjust them based off the anemometer that you are using.

  For more information on the AIoT SenseNode go to: https://anabit.co/products/aiot-sensenode

  Anemometer type (PN: RS-FSJT-NPN):

  NPN open-collector/open-drain pulse output
  GPIO input uses the ESP32-S3 internal pull-up resistor
  Sensor pulls the GPIO pin LOW when a pulse occurs
  Interrupt counts the FALLING edge of each pulse
  Anemometer Specs (PN: RS-FSJT-NPN):

  20 pulses = 1 complete anemometer rotation
  1 rotation per second = 1.75 m/s wind speed
  Measurements calculated:

  Instant wind speed: Based on the latest 1-second sample window

  Average wind speed: Moving average over AVERAGE_WINDOW_SECONDS

  Gust wind speed: Highest 3-second average observed during the last GUST_WINDOW_SECONDS

  Serial behavior:

  The sketch does not continuously print wind data, send any character from the Serial Monitor to
  print the latest wind readings

  Example code developed by Your Anabit LLC © 2025 Licensed under the Apache License, Version 2.0.
