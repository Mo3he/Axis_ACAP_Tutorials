      // Color check: the area picker of the OpenCV track, lesson 2. The
      // picture is the same size as the app's frames, from the same view.
      ready.push((params) => {
        let area = (params.Color_Area || "40,40,20,20").split(",").map(Number); // percent
        let drag = null;
        let moved = false;
        const camera = params.Video_Camera || "1";
        const newPicture = () =>
          ($("colorPicture").src = `/axis-cgi/jpg/image.cgi?camera=${camera}&resolution=640x360&t=${Date.now()}`);

        function drawArea() {
          const canvas = $("colorDraw");
          canvas.width = canvas.clientWidth;
          canvas.height = canvas.clientHeight;
          const ctx = canvas.getContext("2d");
          ctx.clearRect(0, 0, canvas.width, canvas.height);
          const [x, y, w, h] = area.map((v, i) => (v * (i % 2 ? canvas.height : canvas.width)) / 100);
          ctx.lineWidth = 3;
          ctx.strokeStyle = "#000";
          ctx.strokeRect(x, y, w, h);
          ctx.lineWidth = 1;
          ctx.strokeStyle = "#fff";
          ctx.strokeRect(x, y, w, h);
          $("colorArea").value = area.map((v) => v.toFixed(1)).join(",");
        }

        function percent(event) {
          const box = $("colorDraw").getBoundingClientRect();
          const x = ((event.clientX - box.left) / box.width) * 100;
          const y = ((event.clientY - box.top) / box.height) * 100;
          return [Math.min(Math.max(x, 0), 100), Math.min(Math.max(y, 0), 100)];
        }

        // The average color of a small square around a spot of the picture.
        function colorAt([x, y]) {
          const img = $("colorPicture");
          const canvas = document.createElement("canvas");
          canvas.width = img.naturalWidth;
          canvas.height = img.naturalHeight;
          const ctx = canvas.getContext("2d");
          ctx.drawImage(img, 0, 0);
          const px = Math.round((x * canvas.width) / 100);
          const py = Math.round((y * canvas.height) / 100);
          const x0 = Math.min(Math.max(px - 2, 0), canvas.width - 5);
          const y0 = Math.min(Math.max(py - 2, 0), canvas.height - 5);
          const { data } = ctx.getImageData(x0, y0, 5, 5);
          const sum = [0, 0, 0];
          for (let i = 0; i < data.length; i += 4) for (let c = 0; c < 3; c++) sum[c] += data[i + c];
          return "#" + sum.map((v) => Math.round(v / (data.length / 4)).toString(16).padStart(2, "0")).join("");
        }

        const showColor = (hex) => {
          $("colorHex").value = hex;
          if (/^#[0-9a-f]{6}$/i.test(hex)) $("colorPick").value = hex;
        };
        $("colorDraw").onpointerdown = (event) => {
          drag = percent(event);
          moved = false;
          $("colorDraw").setPointerCapture(event.pointerId);
        };
        $("colorDraw").onpointermove = (event) => {
          if (!drag) return;
          const [x, y] = percent(event);
          if (Math.abs(x - drag[0]) + Math.abs(y - drag[1]) < 1) return;
          moved = true;
          area = [Math.min(x, drag[0]), Math.min(y, drag[1]), Math.abs(x - drag[0]), Math.abs(y - drag[1])];
          drawArea();
        };
        $("colorDraw").onpointerup = () => {
          if (drag && !moved) showColor(colorAt(drag));
          drag = null;
        };
        $("colorPick").oninput = () => ($("colorHex").value = $("colorPick").value);
        $("colorRefresh").onclick = newPicture;
        $("colorPicture").onload = drawArea;
        // A camera without a 640x360 picture: take its default size instead.
        $("colorPicture").onerror = () => {
          if ($("colorPicture").src.includes("resolution=")) {
            $("colorPicture").src = `/axis-cgi/jpg/image.cgi?camera=${camera}&t=${Date.now()}`;
          }
        };
        window.addEventListener("resize", drawArea);
        showColor(params.Color_Color || "");
        newPicture();
      });
