// The line of time beside the dates in the history of the town: a needle sews a thread while one reads, and the year
// goes along with it. Whoever drags the needle or presses the line comes to that time. tools/places.py writes the page,
// page.css draws the thread; without this program the dates are a plain list.
{
    const READ = .38;  // so far down the window is the line that one reads
    const seam = document.querySelector(".seam"), thread = seam.querySelector(".thread");
    const [track, sewn, needle, year] = [".track", ".sewn", ".needle", ".year"].map(name => thread.querySelector(name));
    const rows = [...seam.querySelectorAll("[data-year]")], marks = [...track.querySelectorAll("a")];
    const calm = matchMedia("(prefers-reduced-motion: reduce)");
    let tops = [], asked = false, rest = 0;

    const share = y => Math.min(1, Math.max(0, (y - tops[0]) / (tops[tops.length - 1] - tops[0])));

    function sew() {
        const line = scrollY + innerHeight * READ;
        let k = 0;
        while (k + 1 < rows.length && tops[k + 1] <= line) k++;
        const y = share(line) * track.clientHeight;
        sewn.style.height = y + "px";
        needle.style.transform = `translateY(${y - 6}px)`;
        year.textContent = rows[k].dataset.year;
        year.style.transform = `translateY(${y - year.offsetHeight / 2 + 20}px)`;
        const age = rows[k].closest("dl").previousElementSibling.id;
        for (const a of marks) a.classList.toggle("on", a.hash === "#" + age);
        thread.classList.toggle("seen", line > tops[0] - innerHeight * .3 && line < tops[tops.length - 1] + 500);
    }
    function measure() {  // where the dates stand; again when the letters have come and when the window changes
        tops = rows.map(row => row.getBoundingClientRect().top + scrollY);
        for (const a of marks) {
            const first = document.getElementById(a.hash.slice(1)).nextElementSibling.firstElementChild;
            a.style.top = share(tops[rows.indexOf(first)]) * track.clientHeight + "px";
        }
        sew();
    }
    function goTo(event, behavior) {
        const box = track.getBoundingClientRect(), p = Math.min(1, Math.max(0, (event.clientY - box.top) / box.height));
        scrollTo({top: tops[0] + (tops[tops.length - 1] - tops[0]) * p - innerHeight * READ + 2, behavior});
    }

    track.addEventListener("click", event => {
        if (!event.target.closest("a, .needle")) goTo(event, calm.matches ? "instant" : "smooth");
    });
    needle.addEventListener("pointerdown", event => {
        event.preventDefault();
        needle.setPointerCapture(event.pointerId);
    });
    needle.addEventListener("pointermove", event => {
        if (needle.hasPointerCapture(event.pointerId)) goTo(event, "instant");
    });

    addEventListener("scroll", () => {
        thread.classList.add("moving");  // on phones the year shows only then
        clearTimeout(rest);
        rest = setTimeout(() => thread.classList.remove("moving"), 1100);
        if (asked) return;
        asked = true;
        requestAnimationFrame(() => {
            asked = false;
            sew();
        });
    }, {passive: true});
    addEventListener("resize", measure);
    addEventListener("load", measure);
    document.fonts?.ready.then(measure);
    thread.classList.add("ready");
    measure();
}
