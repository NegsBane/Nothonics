#pragma once

#include <Nothonics/Core/String.h>

// Texts between a program and what hosts it: the page around a canvas, or the program that embeds a game (Embedding.h).
// For menus written in HTML around a game, or rules that live in another language.
//
//   while (nextHostMessage(text)) obey(text);        // in the program, each frame
//   tellHost("{\"say\":\"fallen\",\"id\":\"wolf_3\"}");
//
//   const module = await loadNothonics({ onMessage: (text) => { ... } });   // in the page
//   module.post(JSON.stringify({ do: 'spawn', id: 'wolf_3' }));
//
// Messages arrive in order. A page may post before the program runs: they wait. Main thread only.
namespace nt::platform {

bool nextHostMessage(String& out); // false: no more for now
void tellHost(StringView text);

// The other end, for hosts in the same process and for tests.
void postHostMessage(StringView text); // the program gets it from nextHostMessage
// Gets what tellHost says. Null: on the Web the page's onMessage, elsewhere nobody.
void setHostListener(void (*listener)(void* user, StringView text), void* user);

} // namespace nt::platform
