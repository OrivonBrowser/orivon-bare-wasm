import time, os
os.environ['TZ'] = 'EST+05EDT,M3.2.0,M11.1.0'; time.tzset()
print(time.tzname, time.timezone, time.localtime(0).tm_hour, time.localtime(15552000).tm_zone)
os.environ['TZ'] = 'UTC0'; time.tzset()
print(time.tzname, time.timezone, time.localtime(0).tm_hour)
