#include "common/meta/local.h"
#include "common/environment.h"
#include "common/log.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
namespace venture::meta {
namespace {
constexpr std::string_view kLibraryDoc = "4850747515044496";
constexpr std::string_view kItemDoc = "6549406941839522";
bool digits_id(std::string_view id) {
  return id.size() >= 5 &&
         std::ranges::all_of(id, [](unsigned char c) { return std::isdigit(c) != 0; });
}
const std::string *field_value(const http::Fields &fields, std::string_view name);
} // namespace
bool local_account_enabled() {
  const char *mode = environment::getenv("VENTURE_LOCAL_ACCOUNT");
  return mode && std::string_view(mode) == "1";
}
fs::path local_inventory_path() {
  if (const char *path = environment::getenv("VENTURE_INVENTORY"); path && *path)
    return paths::from_utf8(path);
  return paths::data_dir() / "inventory.json";
}
LocalInventory read_local_inventory() {
  LocalInventory inv;
  std::ifstream file(local_inventory_path(), std::ios::binary);
  if (!file)
    return inv; // No inventory file: the account exists and owns nothing.
  std::ostringstream buffer;
  buffer << file.rdbuf();
  const auto text = buffer.str();
  Json json;
  try {
    json = parse_json(text);
  } catch (const std::exception &) {
    throw std::runtime_error("Invalid inventory JSON in " + local_inventory_path().string() +
                           ": [" + text.substr(0, 80) + "]");
  }
  if (const auto &account = field(json, "account"); account.is_object()) {
    if (auto id = str(account, "id"); digits_id(id))
      inv.account_id = id;
    if (auto name = str(account, "name"); !name.empty())
      inv.account_name = name;
  }
  if (const auto &owned = field(json, "owned"); owned.is_array())
    for (const auto &entry : owned) {
      LocalEntry e;
      if (entry.is_string())
        e.id = entry.get<std::string>();
      else if (entry.is_object()) {
        e.id = str(entry, "id");
        e.name = str(entry, "name");
      }
      if (!digits_id(e.id)) {
        log::warn("local", "Ignoring inventory entry {} (not an app id).", e.id.empty() ? "<empty>" : e.id);
        continue;
      }
      if (e.name.empty())
        e.name = "Quest app " + e.id;
      inv.owned.push_back(std::move(e));
    }
  return inv;
}
Session local_session() {
  auto inv = read_local_inventory();
  Session s;
  s.access_token = "local-account";
  s.account_id = inv.account_id;
  s.alias = "local";
  s.display_name = inv.account_name;
  s.source = "local-account";
  return s;
}
std::optional<Json> local_respond(std::string_view url, const http::Fields &fields) {
  if (!local_account_enabled())
    return std::nullopt;
  auto path = url.substr(url.find("//") != std::string_view::npos
                            ? url.find('/', url.find("//") + 2) : 0);
  auto inv = read_local_inventory();
  Json user = {{"id", inv.account_id}, {"alias", "local"}, {"display_name", inv.account_name}};
  if (path.ends_with("/me"))
    return user;
  if (!path.contains("/graphql"))
    return std::nullopt;
  auto doc = field_value(fields, "doc_id");
  if (!doc)
    return std::nullopt;
  auto item_json = [&](const LocalEntry &e, bool with_entitlement) {
    Json item = {{"id", e.id}, {"display_name", e.name}, {"platform", "ANDROID_6DOF"}};
    if (with_entitlement)
      item["is_viewer_entitled"] = true;
    return item;
  };
  if (*doc == kLibraryDoc) {
    Json edges = Json::array();
    for (const auto &e : inv.owned)
      edges.push_back({{"node", {{"item", item_json(e, false)}}}});
    Json entitlements;
    entitlements["edges"] = std::move(edges);
    entitlements["page_info"] = {{"has_next_page", false}};
    Json user_map = user;
    user_map["active_entitlements"] = std::move(entitlements);
    Json response;
    response["data"]["viewer"]["user"] = std::move(user_map);
    return response;
  }

  if (*doc == kItemDoc) {
    std::string want;
    if (auto vars = field_value(fields, "variables")) {
      auto parsed = Json::parse(*vars, nullptr, false);
      if (!parsed.is_discarded())
        want = str(parsed, "itemId");
    }
    auto hit = std::ranges::find(inv.owned, want, &LocalEntry::id);
    Json item = hit == inv.owned.end()
                    ? Json{{"id", want}, {"platform", "ANDROID_6DOF"}, {"is_viewer_entitled", false}}
                    : item_json(*hit, true);
    return Json{{"data", {{"item", item}, {"viewer", {{"user", user}}}}}};
  }
  return std::nullopt;
}
namespace {
const std::string *field_value(const http::Fields &fields, std::string_view name) {
  for (const auto &[key, value] : fields)
    if (key == name)
      return &value;
  return nullptr;
}
} // namespace
} // namespace venture::meta
