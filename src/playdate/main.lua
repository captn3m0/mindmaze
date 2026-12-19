import "CoreLibs/keyboard"

local kb = playdate.keyboard

function playdate.update()
    mm.frame(kb.isVisible())
end

kb.textChangedCallback = function()
    mm.text(kb.text)
end

kb.keyboardWillHideCallback = function(ok)
    mm.done(ok, kb.text)
end

function mm_show(text)
    kb.show(text)
end
