lunarsilo = require('lunarsilo')

STATE1 = lunarsilo.new()
STATE2 = lunarsilo.new()

STATE1:openlibs()
STATE2:openlibs()

STATE1:push(100)
STATE2:push(200)
STATE1:setglobal("baseValue")
STATE2:setglobal("baseValue")

STATE1:pushstring('STATE 1')
STATE2:pushstring('STATE 2')
STATE1:setglobal("threadName")
STATE2:setglobal("threadName")

job = [[ local c = 1 for i = 1, baseValue do if (i % 10) == 0 then c=c+1 print(threadName..': Step '..c) end end print(threadName..': Done') ]]

STATE1:start_thread(job)
STATE2:start_thread(job)



