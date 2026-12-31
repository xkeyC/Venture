#pragma once
// The local account: a Meta-shaped sign-in with no browser and no OAuth,
// for running the library headless (CI, servers, accounts-free setups).
// Enabled with VENTURE_LOCAL_ACCOUNT=1. The owned inventory is a small
// JSON file, VENTURE_INVENTORY or <data>/inventory.json:
//   {"account": {"id": "900000000000000", "name": "Local player"},
//    "owned": ["123456789", {"id": "987654321", "name": "Beat Saber"}]}
// An owned id is Meta's application id (5+ digits); a listed game passes
// every ownership check (inventory verification) without asking Meta.
#include "common/http/client.h"
#include "common/json.h"
#include "common/paths.h"
#include "common/secret_store.h"
#include <optional>
#include <string>
#include <string_view>
#include <vector>
namespace venture::meta {
// VENTURE_LOCAL_ACCOUNT=1 (read through environment::getenv).
bool local_account_enabled();
// VENTURE_INVENTORY, else <data>/inventory.json.
fs::path local_inventory_path();
struct LocalEntry {
  std::string id, name;
};
struct LocalInventory {
  std::string account_id = "900000000000000", account_name = "Local account";
  std::vector<LocalEntry> owned;
};
// Parses the inventory file; throws on malformed JSON, empty when missing.
LocalInventory read_local_inventory();
// The session sign_in() stores: the token is never sent to Meta.
Session local_session();
// Canned Graph replies for /me and the library and item persisted queries;
// nullopt for anything else, which the caller may still fetch online.
std::optional<Json> local_respond(std::string_view url, const http::Fields &fields);
} // namespace venture::meta
