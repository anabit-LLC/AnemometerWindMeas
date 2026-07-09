/*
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
*/

// GPIO pin connected to the anemometer pulse output
const int ANEMOMETER_PIN = 11;   // Change this to your actual GPIO pin
//wind measurement timing variables
const unsigned long SAMPLE_INTERVAL_MS = 1000; //interval for instantanious wind measurement data
const int AVERAGE_WINDOW_SECONDS = 60; //average wind measurement sample tinme
const int GUST_AVERAGE_SECONDS = 3; //wind gust measurement timing
const int GUST_WINDOW_SECONDS = 60; //gust data comes from last 60 seconds of wind data
// Anemometer measurement and conversion constants
const float PULSES_PER_CYCLE = 20.0;
const float MS_PER_CYCLE_PER_SECOND = 1.75;
const float MPH_PER_MS = 2.23694;

// This variable is changed inside the interrupt routine, so it must be marked volatile
volatile unsigned long pulseCount = 0;
// Tracks when the last one-second sample was processed
unsigned long lastSampleTime = 0;
// Stores recent one-second pulse counts for average and gust calculations
unsigned long pulseHistory[AVERAGE_WINDOW_SECONDS] = {0};
// Points to the next location in pulseHistory where a new sample will be stored
int historyIndex = 0;
// Number of valid samples currently stored in pulseHistory, During startup this ramps up from 0 to AVERAGE_WINDOW_SECONDS
int historySamples = 0;
// Stores recent 3-second gust candidate values
float gustHistory[GUST_WINDOW_SECONDS] = {0};
// Points to the next location in gustHistory where a new gust value will be stored
int gustHistoryIndex = 0;
// Number of valid samples currently stored in gustHistory
int gustHistorySamples = 0;

// Latest calculated readings, These are updated once per sample interval and printed only when requested
float latestInstantWindMS = 0.0;
float latestInstantWindMPH = 0.0;
float latestAverageWindMS = 0.0;
float latestAverageWindMPH = 0.0;
float latestGustWindMS = 0.0;
float latestGustWindMPH = 0.0;
// Latest raw pulse count from the most recent sample window
unsigned long latestPulses = 0;

/*
  Interrupt Service Routine
  This function runs automatically every time the anemometer
  pulse input has a falling edge.
  Keep interrupt functions short and simple.
*/
void IRAM_ATTR countPulse() {
  pulseCount++;
}

void setup()
{
  Serial.begin(115200);
  delay(1000);

  //Configure the anemometer pin as an input with internal pull-up.
  pinMode(ANEMOMETER_PIN, INPUT_PULLUP);
  //Attach an interrupt to the anemometer pin. FALLING, from HIGH to LOW, which matches an NPN output pulling the pin low.
  attachInterrupt(digitalPinToInterrupt(ANEMOMETER_PIN), countPulse, FALLING);

  // Initialize the sample timer
  lastSampleTime = millis();
  Serial.println("ESP32-S3 Anemometer Reader Started");
  Serial.println("Send any character to print latest wind data.");
}

void loop()
{
  unsigned long now = millis();

  //timer if statement based on shortest interval measurement
  if (now - lastSampleTime >= SAMPLE_INTERVAL_MS)
  {
    unsigned long elapsedTime = now - lastSampleTime;
    lastSampleTime = now;

    //turn off interupts whiel tallying pulse counts
    noInterrupts();
    unsigned long pulses = pulseCount;
    pulseCount = 0;
    interrupts();

    latestPulses = pulses;

    // Convert elapsed time from milliseconds to seconds
    float elapsedSeconds = elapsedTime / 1000.0;

    /*
      Instant wind speed calculation:
      pulses / 20 = rotations during sample window
      rotations / elapsedSeconds = rotations per second
      rotations per second * 1.75 = wind speed in m/s
    */
    float instantCycles = pulses / PULSES_PER_CYCLE;
    float instantCyclesPerSecond = instantCycles / elapsedSeconds;
    latestInstantWindMS = instantCyclesPerSecond * MS_PER_CYCLE_PER_SECOND;
    latestInstantWindMPH = latestInstantWindMS * MPH_PER_MS;

    /*
      Store this latest one-second pulse count in the circular buffer.
      A circular buffer lets us keep only the most recent samples
      without needing to shift array contents.
    */
    pulseHistory[historyIndex] = pulses;
    historyIndex++;

    // Wrap back to the start of the buffer when the end is reached
    if (historyIndex >= AVERAGE_WINDOW_SECONDS) {
      historyIndex = 0;
    }

    // During startup, count how many valid samples we have collected
    if (historySamples < AVERAGE_WINDOW_SECONDS) {
      historySamples++;
    }

    /*
      Average wind speed calculation: Sum all pulse counts currently stored in the history buffer.
      During startup this may be less than the full averaging window.
    */
    unsigned long totalPulses = 0;
    for (int i = 0; i < historySamples; i++) {
      totalPulses += pulseHistory[i];
    }

    //Convert average pulse rate to wind speed. averagePulsesPerSecond = total pulses / total averaging time
    float averageElapsedSeconds = historySamples * elapsedSeconds;
    float averagePulsesPerSecond = totalPulses / averageElapsedSeconds;
    float averageCyclesPerSecond = averagePulsesPerSecond / PULSES_PER_CYCLE;

    latestAverageWindMS = averageCyclesPerSecond * MS_PER_CYCLE_PER_SECOND;
    latestAverageWindMPH = latestAverageWindMS * MPH_PER_MS;

    //Gust wind speed calculation: First calculate the current 3-second moving average from the most recent pulse samples.
    float gustPulsesPerSecond = calculateRecentPulseAverage(pulseHistory, historySamples, historyIndex, GUST_AVERAGE_SECONDS);
    float gustCyclesPerSecond = gustPulsesPerSecond / PULSES_PER_CYCLE;
    float currentGustWindMS = gustCyclesPerSecond * MS_PER_CYCLE_PER_SECOND;

    //Store this current 3-second gust candidate in another circular buffer. The final gust reading is the highest value in this buffer.
    gustHistory[gustHistoryIndex] = currentGustWindMS;
    gustHistoryIndex++;

    if (gustHistoryIndex >= GUST_WINDOW_SECONDS) {
      gustHistoryIndex = 0;
    }

    if (gustHistorySamples < GUST_WINDOW_SECONDS) {
      gustHistorySamples++;
    }

    //Find the highest 3-second average wind speed observed during the gust window.
    latestGustWindMS = 0.0;

    for (int i = 0; i < gustHistorySamples; i++) {
      if (gustHistory[i] > latestGustWindMS) {
        latestGustWindMS = gustHistory[i];
      }
    }
    latestGustWindMPH = latestGustWindMS * MPH_PER_MS;
  }

  //Only print when the user sends something from the Serial Monitor. This keeps the serial output quiet during normal operation.
  if (Serial.available() > 0) {
    // Clear all received characters from the serial buffer
    while (Serial.available() > 0) {
      Serial.read();
    }
    printWindData();
  }
}

/*
  Calculate the average pulse count over the most recent N samples.
  This is used for the 3-second gust calculation.
  history[]: The circular buffer containing pulse counts
  samples: Number of valid entries currently in the buffer
  currentIndex: The next write location in the circular buffer
  secondsToAverage: Number of most recent samples to average
*/
float calculateRecentPulseAverage(unsigned long history[], int samples, int currentIndex, int secondsToAverage) {
  if (samples == 0) { // Avoid division by zero during startup
    return 0.0;
  }

  // Use either the requested averaging time or the number of samples available
  int count = min(samples, secondsToAverage);
  unsigned long pulseSum = 0;

  // Walk backward through the circular buffer and sum the latest samples
  for (int i = 0; i < count; i++) {
    int index = currentIndex - 1 - i;
    // Wrap around if the index goes below zero
    if (index < 0) {
      index += AVERAGE_WINDOW_SECONDS;
    }
    pulseSum += history[index];
  }
  return pulseSum / float(count);
}

/*
  Print the latest wind readings to the Serial Monitor.
  This function is only called when the user sends any character
  from the Serial Monitor.
*/
void printWindData()
{
  Serial.println();
  Serial.println("Latest Wind Readings");
  Serial.print("Pulses in last sample: ");
  Serial.println(latestPulses);
  Serial.print("Instant: ");
  Serial.print(latestInstantWindMS, 2);
  Serial.print(" m/s, ");
  Serial.print(latestInstantWindMPH, 2);
  Serial.println(" mph");
  Serial.print("Average ");
  Serial.print(historySamples);
  Serial.print("s: ");
  Serial.print(latestAverageWindMS, 2);
  Serial.print(" m/s, ");
  Serial.print(latestAverageWindMPH, 2);
  Serial.println(" mph");
  Serial.print("Gust ");
  Serial.print(GUST_AVERAGE_SECONDS);
  Serial.print("s/");
  Serial.print(GUST_WINDOW_SECONDS);
  Serial.print("s: ");
  Serial.print(latestGustWindMS, 2);
  Serial.print(" m/s, ");
  Serial.print(latestGustWindMPH, 2);
  Serial.println(" mph");
  Serial.println();
}