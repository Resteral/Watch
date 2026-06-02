document.addEventListener('DOMContentLoaded', () => {
  console.log('App Initialized. Fetching live telemetry...');

  const DEVICE_ID = 'KW-S3-001';

  async function fetchTelemetry() {
    try {
      const response = await fetch(`/api/telemetry/${DEVICE_ID}`);
      if (response.ok) {
        const data = await response.json();
        if (data && data.timestamp) {
          console.log('Telemetry Update:', data);
          
          // Update basic stats if elements exist
          const batteryEl = document.getElementById('sidebar-battery-pct');
          if (batteryEl && data.battery_percent !== undefined) {
            batteryEl.textContent = `${data.battery_percent}%`;
          }
          
          const stepEl = document.getElementById('stat-steps');
          if (stepEl && data.step_count !== undefined) {
            stepEl.textContent = data.step_count;
          }

          const hrEl = document.getElementById('stat-hr');
          if (hrEl && data.heart_rate !== undefined) {
            hrEl.textContent = data.heart_rate + ' BPM';
          }
        }
      }
    } catch (err) {
      console.error('Failed to fetch telemetry', err);
    }
  }

  async function fetchLocation() {
    try {
      const response = await fetch(`/api/location/${DEVICE_ID}`);
      if (response.ok) {
        const data = await response.json();
        if (data && data.latitude && data.longitude) {
          console.log('Location Update:', data);
          // If leaflet map exists, we could update the marker here.
        }
      }
    } catch (err) {
      console.error('Failed to fetch location', err);
    }
  }

  // Poll every 5 seconds
  setInterval(fetchTelemetry, 5000);
  setInterval(fetchLocation, 10000);

  // Initial fetch
  fetchTelemetry();
  fetchLocation();
});
