// Both previews use the same logical screen, independent of CSS scale and device pixel ratio.
function bindScreen(target, canvas, ready) {
  let context, image, cancelPointer;

  function paint(buffer, address, x, y, width, height) {
    if (!context) {
      // An existing WebGL canvas cannot acquire a 2D context.
      if (target !== canvas) {
        const replacement = canvas.cloneNode(false);
        canvas.replaceWith(replacement);
        canvas = replacement;
      }
      context = canvas.getContext("2d", { alpha: false });
      ready?.();
    }
    if (image?.data.buffer !== buffer) {
      const pixels = new Uint8ClampedArray(buffer, address, canvas.width * canvas.height * 4);
      image = new ImageData(pixels, canvas.width, canvas.height);
    }
    context.putImageData(image, 0, 0, x, y, width, height);
  }

  function bindPointer(send, down, move, up, cancel) {
    let pointer = null;
    function dispatch(kind, event) {
      // Pointer offsets are local to the captured screen, even during a perspective transition.
      const size = getComputedStyle(target);
      const x = Math.floor(event.offsetX * canvas.width / parseFloat(size.width));
      const y = Math.floor(event.offsetY * canvas.height / parseFloat(size.height));
      send(kind, x, y);
    }

    cancelPointer = () => {
      if (pointer === null) return;
      const id = pointer;
      pointer = null;
      if (target.hasPointerCapture(id)) target.releasePointerCapture(id);
      send(cancel, 0, 0);
    };

    target.addEventListener("pointerdown", event => {
      if (pointer !== null || event.button !== 0 || !event.isPrimary) return;
      pointer = event.pointerId;
      target.setPointerCapture(pointer);
      dispatch(down, event);
    });
    target.addEventListener("pointermove", event => {
      if (event.pointerId === pointer) dispatch(move, event);
    });
    target.addEventListener("pointerup", event => {
      if (event.pointerId !== pointer) return;
      pointer = null;
      dispatch(up, event);
    });
    for (const kind of ["lostpointercapture", "pointercancel"]) {
      target.addEventListener(kind, event => {
        if (event.pointerId === pointer) cancelPointer();
      });
    }
    target.addEventListener("contextmenu", event => event.preventDefault());
    window.addEventListener("blur", cancelPointer);
    document.addEventListener("visibilitychange", () => {
      if (document.hidden) cancelPointer();
    });
  }

  return { bindPointer, paint, cancel: () => cancelPointer?.() };
}
