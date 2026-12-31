// Run with `nix run .#ui-tests`, which starts Basecamp with this app and its dependencies.
import { resolve } from "node:path";

const { test, run } = await import(resolve(process.env.LOGOS_QT_MCP, "test-framework/framework.mjs"));

const appears = (app, texts, timeout = 20000) =>
  app.waitFor(() => app.expectTexts(texts), { timeout, interval: 300, description: texts.join(", ") });

test("shows what the Blood module counted", async (app) => {
  // The table's rows come from blood_census, which got them from modules_state.
  await appears(app, ["Census", "Most used", "modules_state", "blood_census"]);
});

test("filters by name, whatever the case", async (app) => {
  const fields = await app.findByProperty("placeholderText", "Filter by name");
  const field = fields.matches.find((m) => m.type.startsWith("LogosSearchBar"));
  await app.inspector.send("setProperty", { objectId: field.id, property: "text", value: "zz" });
  await appears(app, ["No module matches “zz”"]);
  await app.inspector.send("setProperty", { objectId: field.id, property: "text", value: "CENSUS" });
  await appears(app, ["blood_census_ui_backend"]);
});

run();
