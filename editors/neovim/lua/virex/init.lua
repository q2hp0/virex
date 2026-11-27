local M = {}

function M.setup(opts)
  opts = opts or {}
  local cmd = opts.cmd or { "virex", "lsp" }
  local lspconfig = require("lspconfig")
  local configs = require("lspconfig.configs")

  if not configs.virex then
    configs.virex = {
      default_config = {
        cmd = cmd,
        filetypes = { "virex" },
        root_dir = lspconfig.util.root_pattern(".git", "CMakeLists.txt"),
        single_file_support = true,
        settings = {},
      },
    }
  end

  lspconfig.virex.setup(opts.lsp or {})
end

return M
