      // REST API and live status: the IoT track, lesson 5. The browser keeps
      // one connection open to api/events, and the app writes the status to
      // it whenever something changed. EventSource reconnects by itself.
      ready.push(() => {
        const show = (status) => {
          const lines = [];
          for (const r of Object.values(status.readings))
            lines.push(`${r.label}: ${typeof r.value === "number" ? +r.value.toFixed(2) : r.value}${r.unit ? " " + r.unit : ""}`);
          for (const s of Object.values(status.states)) lines.push(`${s.label}: ${s.active ? "yes" : "no"}`);
          for (const d of Object.values(status.detections)) lines.push(`${d.label}: ${d.objects.map((o) => o.label).join(", ") || "none"}`);
          $("apiStatus").textContent = lines.join("\n") || "(nothing reported yet)";
        };
        const events = new EventSource("api/events");
        events.onmessage = (event) => show(JSON.parse(event.data));
        events.onerror = () => ($("apiStatus").textContent = "(no connection to the app; retrying)");
      });
